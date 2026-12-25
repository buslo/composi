#include "composi/layout/lazy_stack.hpp"

#include "composi/layout/containers.hpp"
#include "composi/layout/node.hpp"

#include "composi/composition/component.hpp"
#include "composi/reactive/state.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <numeric>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace composi::layout {

namespace {

constexpr double kFirstEstimate = 44; // only until the first items have a length

} // namespace

void LazyStackElement::set(Keys keys,
                           LazyItems items,
                           std::vector<std::size_t> indices,
                           Stack options,
                           std::function<void(LazyItems)> request) {
    if (keys != keys_) {
        keep_lengths(keys);
        keys_ = std::move(keys);
    }
    items_ = items;
    indices_ = std::move(indices);
    options_ = options;
    request_ = std::move(request);
}

/// Moves the lengths and the anchor to the new places of their items.
void LazyStackElement::keep_lengths(Keys const &next) {
    std::vector<std::size_t> const &before = *keys_;
    std::vector<std::size_t> const &after = *next;
    // Most changes add an item at the end, so only the items after the first difference need a search.
    auto const same = static_cast<std::size_t>(std::ranges::mismatch(before, after).in1 - before.begin());
    std::unordered_map<std::size_t, std::size_t> moved;
    for (std::size_t i = same; i < after.size() && same < before.size(); ++i) {
        moved.emplace(after[i], i);
    }
    std::vector<std::optional<double>> lengths(after.size());
    std::copy_n(
       lengths_.begin(),
       same,
       lengths.begin());
    for (std::size_t i = same; i < before.size(); ++i) {
        if (auto const it = moved.find(before[i]); it != moved.end()) {
            lengths[it->second] = lengths_[i];
        }
    }
    lengths_ = std::move(lengths);
    if (anchor_ && anchor_->item >= same) {
        auto const it = moved.find(before[anchor_->item]);
        anchor_ = it != moved.end() ? std::optional(Anchor{it->second, anchor_->inside}) : std::nullopt;
    }
}

/// The offer to an item: all the space across the stack, and the ideal size along it.
Proposal LazyStackElement::space_for_item(Proposal proposal) const {
    return axis_ == Axis::Vertical ? Proposal{proposal.width, std::nullopt} : Proposal{std::nullopt, proposal.height};
}

void LazyStackElement::measure_items(Proposal space) {
    for (std::size_t i = 0; i < children().size(); ++i) {
        Size const size = children()[i]->measure(space);
        lengths_[indices_[i]] = axis_ == Axis::Vertical ? size.height : size.width;
    }
    offsets_.resize(lengths_.size() + 1);
    double place = 0;
    for (std::size_t i = 0; i < lengths_.size(); ++i) {
        offsets_[i] = place;
        place += lengths_[i].value_or(estimate_.value_or(kFirstEstimate)) + options_.spacing;
    }
    offsets_.back() = place;
}

double LazyStackElement::length() const {
    return std::max(0.0, end() - options_.spacing);
}

Size LazyStackElement::pick_size(Proposal proposal) {
    Proposal const space = space_for_item(proposal);
    measure_items(space);
    Size largest;
    for (Element *child : children()) {
        Size const size = child->measure(space);
        largest = {std::max(largest.width, size.width), std::max(largest.height, size.height)};
    }
    return axis_ == Axis::Vertical ? Size{proposal.width.value_or(largest.width), length()} : Size{length(), largest.height};
}

void LazyStackElement::place_children(Proposal proposal,
                                      Size size) {
    Proposal const space = space_for_item(proposal);
    measure_items(space); // the last pick_size() can be for another offer
    if (!estimate_ && !children().empty()) {
        // Only here, because a stack also offers a size of zero to find the smallest one.
        double sum = 0;
        for (std::size_t const i : indices_) {
            sum += *lengths_[i];
        }
        estimate_ = std::max(1.0, sum / static_cast<double>(indices_.size()));
        measure_items(space);
    }
    for (std::size_t i = 0; i < children().size(); ++i) {
        Element &child = *children()[i];
        Size const picked = child.measure(space);
        double const along = offsets_[indices_[i]];
        child.place(axis_ == Axis::Vertical ? Point{aligned(options_.align, size.width, picked.width), along}
                                            : Point{
                                                  along,
                                                  aligned(
                                                     options_.align,
                                                     size.height,
                                                     picked.height),
                                              },
                    space);
    }
}

std::size_t LazyStackElement::item_at(double place) const {
    auto const after = std::upper_bound(
       offsets_.begin(),
       offsets_.end() - 1,
       place);
    return static_cast<std::size_t>(std::max<std::ptrdiff_t>(0, after - offsets_.begin() - 1));
}

ItemRange LazyStackElement::items_between(double start,
                                          double end) const {
    if (keys_->empty() || end <= 0 || start >= offsets_.back()) {
        return {};
    }
    return {item_at(start), item_at(end) + 1};
}

/// The range has one more screen on each side, and it stays until less than a half is left. Most scrolls thus create nothing.
ItemRange LazyStackElement::range_for(double start,
                                      double end) const {
    double const screen = end - start;
    ItemRange const now = items_.range;
    ItemRange const near = items_between(start - screen / 2, end + screen / 2);
    bool const covered = near.first < near.last && now.first <= near.first && near.last <= now.last;
    if (covered && offsets_[now.last] - offsets_[now.first] <= 5 * screen) {
        return now;
    }
    return items_between(start - screen, end + screen);
}

bool LazyStackElement::has_new_length() const {
    double const placed = axis_ == Axis::Vertical ? frame().size.height : frame().size.width;
    return std::abs(placed - length()) > 0.5;
}

std::optional<LazyStackElement::Part> LazyStackElement::take_reveal() {
    if (reveal_.version == revealed_ || has_new_length()) {
        return std::nullopt;
    }
    auto const found = std::ranges::find(*keys_, reveal_.key);
    if (found == keys_->end()) {
        revealed_ = reveal_.version;
        return std::nullopt;
    }
    auto const item = static_cast<std::size_t>(found - keys_->begin());
    if (std::ranges::contains(indices_, item)) {
        revealed_ = reveal_.version; // its length is known, so this part is the final one
    }
    return Part{offsets_[item], offsets_[item + 1] - options_.spacing};
}

bool LazyStackElement::show(double start,
                            double end,
                            Element const *focused) {
    if (has_new_length()) {
        return true; // the size came from the old estimate, so the visible part is not correct before the next layout
    }
    anchor_.reset();
    if (start >= 0 && start < offsets_.back()) {
        std::size_t const item = item_at(start);
        anchor_ = Anchor{item, start - offsets_[item]};
    }

    LazyItems wanted{range_for(start, end), std::nullopt};
    // Also for an item in the range, because a change of the data can move it out of the range.
    if (auto const it = std::ranges::find(children(), focused); it != children().end()) {
        wanted.kept = (*keys_)[indices_[static_cast<std::size_t>(it - children().begin())]];
    }
    if (wanted == items_) {
        return false;
    }
    request_(wanted);
    return true;
}

std::optional<double> LazyStackElement::anchor() const {
    return anchor_.transform([this](Anchor const &at) {
        return offsets_[at.item] + std::min(at.inside, offsets_[at.item + 1] - offsets_[at.item]);
    });
}

namespace {

struct LazyStackNode : LayoutNode {
    Axis axis;
    LazyStackElement::Keys keys;
    LazyItems items;
    std::vector<std::size_t> indices;
    Stack options;
    std::function<void(LazyItems)> request;
    RevealItem reveal;
    NodeList content; // one node for each index

    explicit LazyStackNode(Axis a)
        : axis(a) {}
    NodeList build_content() const override {
        return content;
    }
    std::size_t identity_salt() const override {
        return static_cast<std::size_t>(axis);
    }
    std::unique_ptr<Element> make_element() const override {
        return std::make_unique<LazyStackElement>(axis);
    }
    void update(Element &element) const override {
        auto &stack = static_cast<LazyStackElement &>(element);
        stack.set(
           keys,
           items,
           indices,
           options,
           request);
        stack.set_reveal(reveal);
    }
};

/// The items, and the keys that the range belongs to.
struct Shown {
    LazyStackElement::Keys keys;
    LazyItems items;
    bool operator==(Shown const &) const = default;
};

/// Returns the range of the same items in `keys`, so that new items before them do not create them again.
ItemRange find_range(Shown const &shown,
                     std::vector<std::size_t> const &keys) {
    ItemRange range = shown.items.range;
    if (range.first < range.last) {
        std::size_t const first = (*shown.keys)[range.first];
        if (range.first >= keys.size() || keys[range.first] != first) {
            if (auto const it = std::ranges::find(keys, first); it != keys.end()) {
                auto const at = static_cast<std::size_t>(it - keys.begin());
                range = {at, at + range.last - range.first};
            }
        }
    }
    range.last = std::min(range.last, keys.size());
    range.first = std::min(range.first, range.last);
    return range;
}

/// Returns the item of each child, in their order in the list.
std::vector<std::size_t> find_indices(LazyItems const &items,
                                      std::vector<std::size_t> const &keys) {
    std::vector<std::size_t> indices(items.range.last - items.range.first);
    std::iota(
       indices.begin(),
       indices.end(),
       items.range.first);
    if (items.kept) {
        auto const item = static_cast<std::size_t>(std::ranges::find(keys, *items.kept) - keys.begin());
        if (item < items.range.first) {
            indices.insert(indices.begin(), item);
        } else if (item >= items.range.last && item < keys.size()) {
            indices.push_back(item);
        }
    }
    return indices;
}

Chain lazy_stack(Axis axis,
                 std::size_t count,
                 std::function<std::size_t(std::size_t)> const &key,
                 std::function<void(std::size_t)> item,
                 Stack options,
                 RevealItem reveal = {}) {
    std::vector<std::size_t> all(count);
    for (std::size_t i = 0; i < count; ++i) {
        all[i] = key(i);
    }
    auto const keys = std::make_shared<std::vector<std::size_t> const>(std::move(all));
    std::size_t const identity = item.target_type().hash_code();
    auto const shared_item = std::make_shared<std::function<void(std::size_t)> const>(std::move(item));
    // Its own component, so that a scroll does not run the caller again.
    return Chain{std::make_shared<ComponentNode>(
       [=] {
           State<Shown> shown{Shown{}};
           Shown const now = *shown;
           auto node = std::make_shared<LazyStackNode>(axis);
           node->keys = keys;
           node->items = {find_range(now, *keys), now.items.kept};
           node->indices = find_indices(node->items, *keys);
           node->options = options;
           node->reveal = reveal;
           node->request = [=](LazyItems items) {
               shown = Shown{keys, items};
           };
           for (std::size_t const i : node->indices) {
               NodeBuilder const content = [=] {
                   (*shared_item)(i);
               };
               NodePtr one = (axis == Axis::Vertical ? Column({.align = options.align}, content) : Row({.align = options.align}, content)).release();
               one->key = (*keys)[i];
               node->content.push_back(std::move(one));
           }
           BuildContext::emit(std::move(node));
       },
       identity)};
}

} // namespace

Chain LazyColumn(std::size_t count,
                 std::function<std::size_t(std::size_t)> const &key,
                 std::function<void(std::size_t)> item,
                 Stack options,
                 RevealItem reveal) {
    return lazy_stack(
       Axis::Vertical,
       count,
       key,
       std::move(item),
       options,
       reveal);
}

Chain LazyRow(std::size_t count,
              std::function<std::size_t(std::size_t)> const &key,
              std::function<void(std::size_t)> item,
              Stack options) {
    return lazy_stack(
       Axis::Horizontal,
       count,
       key,
       std::move(item),
       options);
}

} // namespace composi::layout
