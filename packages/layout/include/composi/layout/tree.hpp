#pragma once

#include "composi/layout/element.hpp"
#include "composi/layout/geometry.hpp"

#include "composi/composition/applier.hpp"

#include <memory>
#include <span>

namespace composi::layout {

/// An Applier that keeps the elements. A platform calls layout() after each drain(), and then reads the frames.
class Tree : public Applier {
public:
    Tree();
    ~Tree() override;

    PlatformHandle create(Node const &node,
                          PlatformHandle parent) override;
    void update(PlatformHandle handle,
                Node const &node) override;
    void destroy(PlatformHandle handle) override;
    void arrange(PlatformHandle parent,
                 std::span<PlatformHandle const> children) override;

    /// Gives a frame to each element. The root is a Box of this size.
    void layout(Size size);

    Element &root() {
        return *root_;
    }

private:
    std::unique_ptr<Element> root_;
};

} // namespace composi::layout
