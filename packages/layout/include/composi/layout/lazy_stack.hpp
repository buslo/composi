#pragma once

#include "composi/layout/containers.hpp"
#include "composi/layout/element.hpp"
#include "composi/layout/geometry.hpp"

#include "composi/composition/chain.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace composi::layout {

/// Asks a lazy stack to scroll until one item is visible. It does so one time for each new `version`.
struct RevealItem {
    std::size_t key = 0;
    std::size_t version = 0; // 0 asks for nothing
    bool operator==(RevealItem const &) const = default;
};

/// A Column for a long list. It creates only the items near the visible part of the Scroll around it:
///   auto const all = std::make_shared<std::vector<Message> const>(*messages);
///   Scroll([=] {
///       LazyColumn(all->size(), [=](std::size_t i) { return (*all)[i].id; }, [=](std::size_t i) { message_row((*all)[i]); });
///   });
/// `key` gives each item a different number that stays the same when the item moves. `item` declares one item.
/// An item loses its State when it goes far out of view, so keep a State that must stay in the model.
/// The item with the keyboard focus stays, also out of view.
/// It needs a vertical Scroll around it, or the layout gives a std::logic_error. Other elements can come before and after it in the same Scroll.
Chain LazyColumn(std::size_t count,
                 std::function<std::size_t(std::size_t)> const &key,
                 std::function<void(std::size_t)> item,
                 Stack options = {},
                 RevealItem reveal = {});

/// The same as LazyColumn, from left to right, in a horizontal Scroll: `Scroll({.axis = Axis::Horizontal}, [=] { LazyRow(...); })`.
/// It is as high as the highest item that exists now. Use a Frame with a height if the items have different heights.
Chain LazyRow(std::size_t count,
              std::function<std::size_t(std::size_t)> const &key,
              std::function<void(std::size_t)> item,
              Stack options = {});

/// The items [first, last).
struct ItemRange {
    std::size_t first = 0;
    std::size_t last = 0;
    bool operator==(ItemRange const &) const = default;
};

/// The items that a lazy stack creates: a range, and the item with this key, which can be outside of the range.
struct LazyItems {
    ItemRange range;
    std::optional<std::size_t> kept;
    bool operator==(LazyItems const &) const = default;
};

/// The element of LazyColumn and LazyRow. Each child is one item. It knows the length of each item that it placed
/// before, and it uses an estimate for the others. A length is a height in a column, and a width in a row.
/// A platform calls show() after each layout and each scroll.
class LazyStackElement : public Element {
public:
    using Keys = std::shared_ptr<std::vector<std::size_t> const>;

    explicit LazyStackElement(Axis axis)
        : axis_(axis) {}

    /// `indices` has the item of each child, and `request` asks for other items.
    void set(Keys keys,
             LazyItems items,
             std::vector<std::size_t> indices,
             Stack options,
             std::function<void(LazyItems)> request);

    /// Asks for the items around the visible part, from `start` to `end` along this element.
    /// `focused` is the child with the keyboard focus, or null. Its item stays, also out of view.
    /// Returns true if a drain() and a layout must follow.
    bool show(double start,
              double end,
              Element const *focused = nullptr);

    /// The place that the `start` of the last show() has now. The items before it can have other lengths since then.
    /// Empty if no item was there, or if that item is gone.
    std::optional<double> anchor() const;

    void set_reveal(RevealItem reveal) {
        reveal_ = reveal;
    }

    /// A part of the stack, from `start` to `end`.
    struct Part {
        double start;
        double end;
    };

    /// The item that must become visible, or nothing. The part is an estimate until the item exists, so the scroll asks again after each layout.
    std::optional<Part> take_reveal();

    Axis axis() const {
        return axis_;
    }

    /// A scroll of the platform calls connect() when it finds this element. Without that, nobody calls show().
    void connect() {
        connected_ = true;
    }
    bool is_connected() const {
        return connected_;
    }

protected:
    Size pick_size(Proposal proposal) override;
    void place_children(Proposal proposal,
                        Size size) override;

private:
    struct Anchor {
        std::size_t item;
        double inside; // the distance from the start of the item
    };

    Proposal space_for_item(Proposal proposal) const;
    void keep_lengths(Keys const &next);
    void measure_items(Proposal space);
    bool has_new_length() const; // the frame is from the layout before
    double end() const {
        return offsets_.back();
    }
    double length() const; // of all items, without the last spacing
    std::size_t item_at(double place) const;
    ItemRange items_between(double start,
                            double end) const;
    ItemRange range_for(double start,
                        double end) const;

    Axis axis_;
    bool connected_ = false;
    Stack options_;
    Keys keys_ = std::make_shared<std::vector<std::size_t> const>();
    LazyItems items_;
    std::vector<std::size_t> indices_;
    std::function<void(LazyItems)> request_;
    std::vector<std::optional<double>> lengths_; // empty for an item that had no measure yet
    std::vector<double> offsets_{0};             // the start of each item, and the end of the last one
    std::optional<double> estimate_;             // the mean length of the first items. It stays, so that the scroll bar is calm
    std::optional<Anchor> anchor_;
    RevealItem reveal_;
    std::size_t revealed_ = 0; // the last version that is done
};

} // namespace composi::layout
