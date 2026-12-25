#include "composi/ui/platform/window_content.hpp"

#include "composi/ui/platform/component.hpp"
#include "composi/ui/platform/platform.hpp"

#include "composi/composition/build_context.hpp"
#include "composi/composition/component.hpp"
#include "composi/layout/node.hpp"
#include "composi/reactive/state.hpp"

#include <memory>
#include <optional>

namespace composi::ui {
namespace {

struct Tiers {
    SizeTier width;
    SizeTier height;
    bool operator==(Tiers const &) const = default;
};

/// Takes no space. It reads the size of the window from its proposal, because only the layout knows it.
class TierElement : public layout::Element {
public:
    std::optional<State<Tiers>> tiers;

protected:
    layout::Size pick_size(layout::Proposal) override {
        return {};
    }
    void place_children(layout::Proposal proposal,
                        layout::Size) override {
        Tiers const now{
            width_tier_of(proposal.width.value_or(0)),
            height_tier_of(proposal.height.value_or(0)),
        };
        if (now != tiers->peek()) {
            after_layout([state = *tiers, now] {
                state = now;
            });
        }
    }
};

struct TierNode : layout::LayoutNode {
    State<Tiers> tiers;
    explicit TierNode(State<Tiers> t)
        : tiers(std::move(t)) {}
    std::unique_ptr<layout::Element> make_element() const override {
        return std::make_unique<TierElement>();
    }
    void update(layout::Element &element) const override {
        auto &reader = static_cast<TierElement &>(element);
        reader.tiers.reset(); // a State has no assignment of the handle
        reader.tiers.emplace(tiers);
    }
};

} // namespace

NodeList window_content(NodeBuilder const &content,
                        WindowOptions const &options,
                        WindowButtons const &buttons) {
    if (!content) {
        return {};
    }
    // The first run comes before the first layout, so it uses the size from the options.
    Tiers const first{width_tier_of(options.width), height_tier_of(options.height)};
    return {component([=] {
                State const tiers{first};
                auto node = std::make_shared<ComponentNode>(content.body(), content.identity());
                node->locals = {window_metrics.with({
                    .buttons = buttons,
                    .width_tier = (*tiers).width,
                    .height_tier = (*tiers).height,
                })};
                BuildContext::emit(std::move(node));
                BuildContext::emit(std::make_shared<TierNode>(tiers));
            }).release()};
}

} // namespace composi::ui
