#include "compose/layout/lazy_column.hpp"

#include "compose/layout/containers.hpp"
#include "compose/layout/node.hpp"

#include "compose/composition/component.hpp"
#include "compose/reactive/state.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <numeric>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace compose::layout {

namespace {

constexpr double kFirstEstimate = 44; // only until the first rows have a height

} // namespace

void LazyColumnElement::set(Keys keys, LazyRows rows, std::vector<std::size_t> indices, double spacing, std::function<void(LazyRows)> request) {
    if (keys != keys_) {
        keep_heights(keys);
        keys_ = std::move(keys);
    }
    rows_ = rows;
    indices_ = std::move(indices);
    spacing_ = spacing;
    request_ = std::move(request);
}

/// Moves the heights and the anchor to the new places of their rows.
void LazyColumnElement::keep_heights(Keys const &next) {
    std::vector<std::size_t> const &before = *keys_;
    std::vector<std::size_t> const &after = *next;
    // Most changes add a row at the end, so only the rows after the first difference need a search.
    auto const same = static_cast<std::size_t>(std::ranges::mismatch(before, after).in1 - before.begin());
    std::unordered_map<std::size_t, std::size_t> moved;
    for (std::size_t i = same; i < after.size() && same < before.size(); ++i) {
        moved.emplace(after[i], i);
    }
    std::vector<std::optional<double>> heights(after.size());
    std::copy_n(heights_.begin(), same, heights.begin());
    for (std::size_t i = same; i < before.size(); ++i) {
        if (auto const it = moved.find(before[i]); it != moved.end()) {
            heights[it->second] = heights_[i];
        }
    }
    heights_ = std::move(heights);
    if (anchor_ && anchor_->row >= same) {
        auto const it = moved.find(before[anchor_->row]);
        anchor_ = it != moved.end() ? std::optional(Anchor{it->second, anchor_->inside}) : std::nullopt;
    }
}

void LazyColumnElement::measure_rows(std::optional<double> width) {
    double sum = 0;
    for (std::size_t i = 0; i < children().size(); ++i) {
        double const height = children()[i]->measure({width, std::nullopt}).height;
        heights_[indices_[i]] = height;
        sum += height;
    }
    if (!estimate_ && !children().empty()) {
        estimate_ = std::max(1.0, sum / static_cast<double>(children().size()));
    }
    offsets_.resize(heights_.size() + 1);
    double y = 0;
    for (std::size_t i = 0; i < heights_.size(); ++i) {
        offsets_[i] = y;
        y += heights_[i].value_or(estimate_.value_or(kFirstEstimate)) + spacing_;
    }
    offsets_.back() = y;
}

Size LazyColumnElement::pick_size(Proposal proposal) {
    measure_rows(proposal.width);
    double width = 0;
    for (Element *child : children()) {
        width = std::max(width, child->measure({proposal.width, std::nullopt}).width);
    }
    return {proposal.width.value_or(width), std::max(0.0, end() - spacing_)};
}

void LazyColumnElement::place_children(Proposal proposal, Size size) {
    measure_rows(proposal.width); // the last pick_size() can be for another width
    Proposal const space{proposal.width, std::nullopt};
    for (std::size_t i = 0; i < children().size(); ++i) {
        Element &child = *children()[i];
        child.place({aligned(Align::Center, size.width, child.measure(space).width), offsets_[indices_[i]]}, space);
    }
}

std::size_t LazyColumnElement::row_at(double y) const {
    auto const after = std::upper_bound(offsets_.begin(), offsets_.end() - 1, y);
    return static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, after - offsets_.begin() - 1));
}

RowRange LazyColumnElement::rows_between(double top, double bottom) const {
    if (keys_->empty() || bottom <= 0 || top >= end()) {
        return {};
    }
    return {row_at(top), row_at(bottom) + 1};
}

/// The range has one more screen on each side, and it stays until less than a half is left. Most scrolls thus create nothing.
RowRange LazyColumnElement::range_for(double top, double bottom) const {
    double const screen = bottom - top;
    RowRange const now = rows_.range;
    RowRange const near = rows_between(top - screen / 2, bottom + screen / 2);
    bool const covered = near.first < near.last && now.first <= near.first && near.last <= now.last;
    if (covered && offsets_[now.last] - offsets_[now.first] <= 5 * screen) {
        return now;
    }
    return rows_between(top - screen, bottom + screen);
}

bool LazyColumnElement::show(double top, double bottom, Element const *focused) {
    anchor_.reset();
    if (top >= 0 && top < end()) {
        std::size_t const row = row_at(top);
        anchor_ = Anchor{row, top - offsets_[row]};
    }

    LazyRows wanted{range_for(top, bottom), std::nullopt};
    // Also for a row in the range, because a change of the data can move it out of the range.
    if (auto const it = std::ranges::find(children(), focused); it != children().end()) {
        wanted.kept = (*keys_)[indices_[static_cast<std::size_t>(it - children().begin())]];
    }
    if (wanted == rows_) {
        return false;
    }
    request_(wanted);
    return true;
}

std::optional<double> LazyColumnElement::anchor() const {
    return anchor_.transform([this](Anchor const &at) { return offsets_[at.row] + std::min(at.inside, height(at.row)); });
}

namespace {

struct LazyColumnNode : LayoutNode {
    LazyColumnElement::Keys keys;
    LazyRows rows;
    std::vector<std::size_t> indices;
    double spacing = 0;
    std::function<void(LazyRows)> request;
    NodeList content; // one node for each index

    NodeList build_content() const override { return content; }
    std::unique_ptr<Element> make_element() const override { return std::make_unique<LazyColumnElement>(); }
    void update(Element &element) const override { static_cast<LazyColumnElement &>(element).set(keys, rows, indices, spacing, request); }
};

/// The rows, and the keys that the range belongs to.
struct Shown {
    LazyColumnElement::Keys keys;
    LazyRows rows;
    bool operator==(Shown const &) const = default;
};

/// Returns the range of the same rows in `keys`, so that new rows above them do not create them again.
RowRange find_range(Shown const &shown, std::vector<std::size_t> const &keys) {
    RowRange rows = shown.rows.range;
    if (rows.first < rows.last) {
        std::size_t const first = (*shown.keys)[rows.first];
        if (rows.first >= keys.size() || keys[rows.first] != first) {
            if (auto const it = std::ranges::find(keys, first); it != keys.end()) {
                auto const at = static_cast<std::size_t>(it - keys.begin());
                rows = {at, at + rows.last - rows.first};
            }
        }
    }
    rows.last = std::min(rows.last, keys.size());
    rows.first = std::min(rows.first, rows.last);
    return rows;
}

/// Returns the row of each child, in their order in the list.
std::vector<std::size_t> find_indices(LazyRows const &rows, std::vector<std::size_t> const &keys) {
    std::vector<std::size_t> indices(rows.range.last - rows.range.first);
    std::iota(indices.begin(), indices.end(), rows.range.first);
    if (rows.kept) {
        auto const row = static_cast<std::size_t>(std::ranges::find(keys, *rows.kept) - keys.begin());
        if (row < rows.range.first) {
            indices.insert(indices.begin(), row);
        } else if (row >= rows.range.last && row < keys.size()) {
            indices.push_back(row);
        }
    }
    return indices;
}

} // namespace

Chain LazyColumn(std::size_t count, std::function<std::size_t(std::size_t)> const &key, std::function<void(std::size_t)> row, LazyOptions options) {
    std::vector<std::size_t> all(count);
    for (std::size_t i = 0; i < count; ++i) {
        all[i] = key(i);
    }
    auto const keys = std::make_shared<std::vector<std::size_t> const>(std::move(all));
    std::size_t const identity = row.target_type().hash_code();
    auto const shared_row = std::make_shared<std::function<void(std::size_t)> const>(std::move(row));
    // Its own component, so that a scroll does not run the caller again.
    return Chain{std::make_shared<ComponentNode>([=] {
        State<Shown> shown{Shown{}};
        Shown const now = *shown;
        auto node = std::make_shared<LazyColumnNode>();
        node->keys = keys;
        node->rows = {find_range(now, *keys), now.rows.kept};
        node->indices = find_indices(node->rows, *keys);
        node->spacing = options.spacing;
        node->request = [=](LazyRows rows) { shown = Shown{keys, rows}; };
        for (std::size_t const i : node->indices) {
            NodePtr content = Column([=] { (*shared_row)(i); }).release();
            content->key = (*keys)[i];
            node->content.push_back(std::move(content));
        }
        BuildContext::emit(std::move(node));
    }, identity)};
}

} // namespace compose::layout
