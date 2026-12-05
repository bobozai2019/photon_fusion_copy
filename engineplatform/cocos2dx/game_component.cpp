#include "game_component.hpp"
#include "2d/CCNode.h"
#include "base/CCRefPtr.h"
#include "base/CCScheduler.h"

namespace netcode::cocos {
namespace {
const char module_anchor = 0;
}
GameComponent* GameComponent::create(std::unique_ptr<ScriptGame> game) {
        if (!game)
            return nullptr;
        auto instance = std::unique_ptr<GameComponent>(new GameComponent);
        if (!instance->init())
            return nullptr;
        instance->game_ = std::move(game);
        instance->autorelease();
        return instance.release();
    }

const char* GameComponent::platform_build_id() noexcept { return NETCODE_PLATFORM_BUILD_ID; }
void GameComponent::onExit() {
    ++attachment_;
    Component::onExit();
}

void GameComponent::onRemove() {
    ++attachment_;
    Component::onRemove();
}

void GameComponent::update(float) {
    auto* owner = getOwner();
    if (!owner || !isEnabled()) return;
    // The scheduler drains this queue after all component maps have been visited.
    owner->getScheduler()->performFunctionInCocosThread(
        [self = cocos2d::RefPtr<GameComponent>(this), attachment = attachment_] {
            const auto live = [&] {
                return self->attachment_ == attachment && self->getOwner() && self->isEnabled();
            };
            if (!live()) return;
            const auto game = self->game_;
            game->pump(Clock::now());
            if (!live() || !game->active()) return;
            for (const auto& event : game->take_events()) {
                if (auto callback = self->on_event) callback(event);
                if (!live() || !game->active()) return;
            }
            while (auto* call = game->next_typed()) {
                auto event = *call;
                game->pop_typed();
                const auto handler = self->methods_.find(event.method);
                if (handler != self->methods_.end())
                    if (auto callback = handler->second) callback(event.sender, event.object, event.values);
                if (!live() || !game->active()) return;
            }
            if (auto callback = self->on_frame) callback();
        });
}

GameComponent* GameComponent::create_with_provider(std::string_view endpoint, SessionOptions options,
                                                   const ReplicationLayout& layout, const ProviderConfig& provider) {
    auto opened = open_provider_game(provider, endpoint, options, layout, &module_anchor);
    auto* component = create(std::move(opened.game));
    if (component) component->provider_ = std::move(opened.provider);
    return component;
}
}
