#pragma once

#include "element.hpp"

#include "compose/composition/applier.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace term {

/// Keeps the elements, the focus, and the text on the screen. The reconciler calls the Applier part.
class Screen : public compose::Applier {
public:
  compose::PlatformHandle create(compose::Node const &node, compose::PlatformHandle parent) override;
  void update(compose::PlatformHandle handle, compose::Node const &node) override;
  void destroy(compose::PlatformHandle handle) override;
  void arrange(compose::PlatformHandle parent, std::span<compose::PlatformHandle const> children) override;

  /// Returns the text of the whole screen, with escape codes.
  std::string render();

  /// Handles one key: a character, or an escape sequence such as "\x1b[A".
  void press(std::string_view key);

private:
  std::vector<Element *> focusable() const;
  Element *focused();
  void move_focus(int step);

  Element root_;
  Element *focus_ = nullptr;
  std::size_t focus_index_ = 0; // finds a near element when the focused one is gone
};

} // namespace term
