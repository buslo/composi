#pragma once

#include "compose/layout/element.hpp"
#include "compose/layout/geometry.hpp"

#include "compose/composition/chain.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace compose::layout {

struct LazyOptions {
    double spacing = 0; // between two rows
};

/// A Column for a long list. It creates only the rows near the visible part of the Scroll around it:
///   auto const all = std::make_shared<std::vector<Message> const>(*messages);
///   Scroll([=] {
///       LazyColumn(all->size(), [=](std::size_t i) { return (*all)[i].id; }, [=](std::size_t i) { message_row((*all)[i]); });
///   });
/// `key` gives each row a different number that stays the same when the row moves. `row` declares one row.
/// A row loses its State when it goes far out of view, so keep a State that must stay in the model.
/// The row with the keyboard focus stays, also out of view.
/// Without a Scroll around it, it shows no rows. Other elements can come before and after it in the same Scroll.
Chain LazyColumn(std::size_t count, std::function<std::size_t(std::size_t)> const &key, std::function<void(std::size_t)> row, LazyOptions options = {});

/// The rows [first, last).
struct RowRange {
    std::size_t first = 0;
    std::size_t last = 0;
    bool operator==(RowRange const &) const = default;
};

/// The rows that a LazyColumn creates: a range, and the row with this key, which can be outside of the range.
struct LazyRows {
    RowRange range;
    std::optional<std::size_t> kept;
    bool operator==(LazyRows const &) const = default;
};

/// The element of LazyColumn. Each child is one row. It knows the height of each row that it
/// measured before, and it uses an estimate for the others. A platform calls show() after each layout and each scroll.
class LazyColumnElement : public Element {
public:
    using Keys = std::shared_ptr<std::vector<std::size_t> const>;

    /// `indices` has the row of each child, and `request` asks for other rows.
    void set(Keys keys, LazyRows rows, std::vector<std::size_t> indices, double spacing, std::function<void(LazyRows)> request);

    /// Asks for the rows around the visible part, from `top` to `bottom` in this element.
    /// `focused` is the child with the keyboard focus, or null. Its row stays, also out of view.
    /// Returns true if it asked. The next drain() then creates the rows, and they need a layout.
    bool show(double top, double bottom, Element const *focused = nullptr);

    /// The place that the `top` of the last show() has now. The rows above it can have other heights since then.
    /// Empty if no row was there, or if that row is gone.
    std::optional<double> anchor() const;

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal, Size size) override;

private:
    struct Anchor {
        std::size_t row;
        double inside; // the distance from the top of the row
    };

    void keep_heights(Keys const &next);
    void measure_rows(std::optional<double> width);
    double height(std::size_t row) const { return offsets_[row + 1] - offsets_[row]; } // with the spacing
    double end() const { return offsets_.back(); }
    std::size_t row_at(double y) const;
    RowRange rows_between(double top, double bottom) const;
    RowRange range_for(double top, double bottom) const;

    Keys keys_ = std::make_shared<std::vector<std::size_t> const>();
    LazyRows rows_;
    std::vector<std::size_t> indices_;
    double spacing_ = 0;
    std::function<void(LazyRows)> request_;
    std::vector<std::optional<double>> heights_; // empty for a row that had no measure yet
    std::vector<double> offsets_{0};             // the top of each row, and the end of the last one
    std::optional<double> estimate_;             // the mean height of the first rows. It stays, so that the scroll bar is calm
    std::optional<Anchor> anchor_;
};

} // namespace compose::layout
