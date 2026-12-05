#include "native_nodes.hpp"
#include "native_session.hpp"
#include "scene_binding.hpp"
#include <algorithm>
#include <cmath>

#include <godot_cpp/classes/character_body2d.hpp>
#include <godot_cpp/classes/character_body3d.hpp>
#include <godot_cpp/classes/rigid_body2d.hpp>
#include <godot_cpp/classes/rigid_body3d.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

#define NETCODE_PROPERTY(Class, name, ...) \
    ClassDB::bind_method(D_METHOD("get_" #name), &Class::get_##name); \
    ClassDB::bind_method(D_METHOD("set_" #name, "value"), &Class::set_##name); \
    ADD_PROPERTY(PropertyInfo(__VA_ARGS__), "set_" #name, "get_" #name)

void NetcodeReplicationConfig::_bind_methods()
{
    NETCODE_PROPERTY(NetcodeReplicationConfig, properties, Variant::ARRAY, "properties",
                     PROPERTY_HINT_ARRAY_TYPE, "NodePath");
    NETCODE_PROPERTY(NetcodeReplicationConfig, limits, Variant::DICTIONARY, "limits");
    NETCODE_PROPERTY(NetcodeReplicationConfig, smooth_properties, Variant::ARRAY, "smooth_properties",
                     PROPERTY_HINT_ARRAY_TYPE, "NodePath");
    NETCODE_PROPERTY(NetcodeReplicationConfig, angle_properties, Variant::ARRAY, "angle_properties",
                     PROPERTY_HINT_ARRAY_TYPE, "NodePath");
    NETCODE_PROPERTY(NetcodeReplicationConfig, apply_proxy_changes_only, Variant::BOOL, "apply_proxy_changes_only");
    ClassDB::bind_method(D_METHOD("get_sync_interval_frames"), &NetcodeReplicationConfig::get_sync_interval_frames);
    ClassDB::bind_method(D_METHOD("set_sync_interval_frames", "frames"), &NetcodeReplicationConfig::set_sync_interval_frames);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "sample_interval", PROPERTY_HINT_RANGE, "1,2147483647,1"),
                 "set_sync_interval_frames", "get_sync_interval_frames");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "sync_interval_frames", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE),
                 "set_sync_interval_frames", "get_sync_interval_frames");
    NETCODE_PROPERTY(NetcodeReplicationConfig, property_sync_intervals, Variant::DICTIONARY, "property_sync_intervals");
}

void NetcodeReplicationConfig::set_sync_interval_frames(int frames)
{
    if (frames < 1) frames = 1;
    if (frames == sync_interval_frames_) return;
    sync_interval_frames_ = frames;
    ++interval_revision_;
    emit_changed();
}

void NetcodeReplicationConfig::set_property_sync_intervals(const Dictionary& intervals)
{
    Dictionary next;
    const auto keys = intervals.keys();
    for (int64_t i = 0; i < keys.size(); ++i) {
        const Variant key = keys[i];
        const Variant frames = intervals[key];
        if ((key.get_type() != Variant::NODE_PATH && key.get_type() != Variant::STRING) ||
            frames.get_type() != Variant::INT || int64_t(frames) < 1) continue;
        NodePath path = key;
        if (path.is_absolute() || !path.get_subname_count()) continue;
        if (!path.get_name_count()) path = NodePath(String(".") + String(path));
        next[path] = std::min<int64_t>(int64_t(frames), INT32_MAX);
    }
    if (next == property_intervals_) return;
    property_intervals_ = next;
    ++interval_revision_;
    emit_changed();
}

void NetcodeReplicationConfig::set_properties(const TypedArray<NodePath>& paths)
{
    properties_ = paths.duplicate();
    emit_changed();
}

void NetcodeReplicationConfig::set_limits(const Dictionary& limits)
{
    limits_ = limits.duplicate();
    emit_changed();
}

void NetcodeReplicationConfig::set_smooth_properties(const TypedArray<NodePath>& paths)
{
    smooth_ = paths.duplicate();
    emit_changed();
}

void NetcodeReplicationConfig::set_angle_properties(const TypedArray<NodePath>& paths)
{
    angles_ = paths.duplicate();
    emit_changed();
}

void NetcodeReplicationConfig::set_apply_proxy_changes_only(bool enabled)
{
    if (enabled == proxy_changes_only_) return;
    proxy_changes_only_ = enabled;
    emit_changed();
}

void NetcodeReplicator::_bind_methods()
{
    NETCODE_PROPERTY(NetcodeReplicator, root_path, Variant::NODE_PATH, "root_path");
    NETCODE_PROPERTY(NetcodeReplicator, replication_config, Variant::OBJECT, "replication_config",
                     PROPERTY_HINT_RESOURCE_TYPE, "NetcodeReplicationConfig");
    NETCODE_PROPERTY(NetcodeReplicator, sample_interval, Variant::INT, "sample_interval",
                     PROPERTY_HINT_RANGE, "0,2147483647,1,suffix:frames");
    NETCODE_PROPERTY(NetcodeReplicator, update_interval, Variant::INT, "update_interval",
                     PROPERTY_HINT_RANGE, "1,65535,1,suffix:steps");
    NETCODE_PROPERTY(NetcodeReplicator, object_interpolation_time, Variant::FLOAT, "object_interpolation_time",
                     PROPERTY_HINT_RANGE, "0.01,1.0,0.005,suffix:s");
    ADD_GROUP("Interest", "");
    NETCODE_PROPERTY(NetcodeReplicator, interest_mode, Variant::INT, "interest_mode",
                     PROPERTY_HINT_ENUM, "Global,Area,User");
    NETCODE_PROPERTY(NetcodeReplicator, spatial_interest, Variant::BOOL, "spatial_interest",
                     PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NONE);
    NETCODE_PROPERTY(NetcodeReplicator, spatial_position_property, Variant::STRING_NAME, "spatial_position_property");
    NETCODE_PROPERTY(NetcodeReplicator, user_keys, Variant::PACKED_INT64_ARRAY, "user_keys");
    NETCODE_PROPERTY(NetcodeReplicator, interest_destroy_on_exit, Variant::BOOL, "interest_destroy_on_exit");
    ADD_GROUP("Root Replication", "root_");
    NETCODE_PROPERTY(NetcodeReplicator, root_replication_mode, Variant::INT, "root_replication_mode",
                     PROPERTY_HINT_ENUM, "None,Auto");
    NETCODE_PROPERTY(NetcodeReplicator, root_global_coordinates, Variant::BOOL, "root_global_coordinates");
    ADD_GROUP("Advanced RPC", "");
    NETCODE_PROPERTY(NetcodeReplicator, rpc_methods, Variant::PACKED_STRING_ARRAY, "rpc_methods");
    BIND_ENUM_CONSTANT(INTEREST_GLOBAL);
    BIND_ENUM_CONSTANT(INTEREST_AREA);
    BIND_ENUM_CONSTANT(INTEREST_USER);
    BIND_ENUM_CONSTANT(NONE);
    BIND_ENUM_CONSTANT(AUTO);
    ClassDB::bind_method(D_METHOD("replication_root"), &NetcodeReplicator::replication_root);
    ClassDB::bind_method(D_METHOD("_target", "path"), &NetcodeReplicator::target);
    ClassDB::bind_method(D_METHOD("_canonical", "path"), &NetcodeReplicator::canonical);
    ClassDB::bind_method(D_METHOD("_auto_paths"), &NetcodeReplicator::auto_paths);
    ClassDB::bind_method(D_METHOD("has_authority"), &NetcodeReplicator::has_authority);
    ClassDB::bind_method(D_METHOD("is_write_ready"), &NetcodeReplicator::is_write_ready);
    ClassDB::bind_method(D_METHOD("get_object_id"), &NetcodeReplicator::get_object_id);
    MethodInfo rpc_info("rpc_to", PropertyInfo(Variant::INT, "target"), PropertyInfo(Variant::CALLABLE, "method"));
    rpc_info.return_val = PropertyInfo(Variant::OBJECT, "", PROPERTY_HINT_RESOURCE_TYPE, "NetcodeRpcResult");
    ClassDB::bind_vararg_method(METHOD_FLAG_NORMAL, "rpc_to", &NetcodeReplicator::rpc_to, rpc_info);
    ADD_SIGNAL(MethodInfo("spawned"));
    ADD_SIGNAL(MethodInfo("authority_changed", PropertyInfo(Variant::BOOL, "has_authority")));
}

int NetcodeReplicator::effective_sample_interval() const
{
    return sample_interval_ ? sample_interval_ : (config_.is_valid() ? config_->get_sync_interval_frames() : 1);
}

void NetcodeReplicator::set_sample_interval(int frames)
{
    sample_interval_ = std::max(0, frames);
}

void NetcodeReplicator::set_update_interval(int steps)
{
    update_interval_ = std::clamp(steps, 1, int(UINT16_MAX));
    if (game_.is_valid() && object_id_) game_->set_object_update_interval(object_id_, update_interval_);
}

void NetcodeReplicator::set_object_interpolation_time(double seconds)
{
    if (std::isfinite(seconds)) interpolation_time_ = std::clamp(seconds, 0.01, 1.0);
}

int NetcodeReplicator::get_interest_mode() const
{
    if (interest_mode_ >= 0) return interest_mode_;
    if (spatial_interest_) return INTEREST_AREA;
    return user_keys_.is_empty() ? INTEREST_GLOBAL : INTEREST_USER;
}

void NetcodeReplicator::set_interest_mode(int mode)
{
    if (mode < INTEREST_GLOBAL || mode > INTEREST_USER) return;
    interest_mode_ = mode;
    notify_property_list_changed();
}

void NetcodeReplicator::set_spatial_interest(bool enabled)
{
    interest_mode_ = -1;
    spatial_interest_ = enabled;
    notify_property_list_changed();
}

PackedInt64Array NetcodeReplicator::active_user_keys() const
{
    return interest_mode_ < 0 || interest_mode_ == INTEREST_USER ? user_keys_ : PackedInt64Array();
}

void NetcodeReplicator::_validate_property(PropertyInfo& property) const
{
    const auto mode = get_interest_mode();
    if (property.name == StringName("user_keys") && mode != INTEREST_USER) {
        property.usage &= ~(PROPERTY_USAGE_EDITOR | PROPERTY_USAGE_STORAGE);
    } else if ((property.name == StringName("spatial_position_property") && mode != INTEREST_AREA) ||
               (property.name == StringName("interest_destroy_on_exit") && mode == INTEREST_GLOBAL)) {
        property.usage &= ~PROPERTY_USAGE_EDITOR;
    } else if (property.name == StringName("root_global_coordinates")) {
        auto* root = replication_root();
        if (root_mode_ != AUTO || (!Object::cast_to<Node2D>(root) && !Object::cast_to<Node3D>(root)) ||
            Object::cast_to<RigidBody2D>(root) || Object::cast_to<RigidBody3D>(root))
            property.usage &= ~PROPERTY_USAGE_EDITOR;
    }
}

void NetcodeReplicator::set_root_path(const NodePath& path)
{
    root_path_ = path;
    root_is_parent_ = path == NodePath("..");
    notify_property_list_changed();
}

Node* NetcodeReplicator::replication_root() const
{
    if (!root_is_parent_ && (root_path_.is_empty() || root_path_.is_absolute() || root_path_.get_subname_count())) {
        return nullptr;
    }
    auto* root = root_is_parent_ ? get_parent() : get_node_or_null(root_path_);
    return Object::cast_to<NetcodeReplicator>(root) ? nullptr : root;
}

Node* NetcodeReplicator::target(const NodePath& path) const
{
    auto* root = replication_root();
    if (!root || path.is_absolute() || !path.get_subname_count()) {
        return nullptr;
    }
    auto* node = path.get_name_count()
        ? root->get_node_or_null(NodePath(path.get_concatenated_names()))
        : root;
    return node == root || (node && root->is_ancestor_of(node)) ? node : nullptr;
}

NodePath NetcodeReplicator::canonical(const NodePath& path) const
{
    auto* node = target(path);
    if (!node) {
        return {};
    }
    return NodePath(String(replication_root()->get_path_to(node)) + ":" + path.get_concatenated_subnames());
}

TypedArray<NodePath> NetcodeReplicator::auto_paths() const
{
    TypedArray<NodePath> paths;
    auto* root = replication_root();
    if (root_mode_ != AUTO || !root || Object::cast_to<RigidBody2D>(root) || Object::cast_to<RigidBody3D>(root)) {
        return paths;
    }
    if (Object::cast_to<Node3D>(root)) {
        paths.push_back(NodePath(global_coordinates_ ? ".:global_position" : ".:position"));
        paths.push_back(NodePath(global_coordinates_ ? ".:global_rotation" : ".:quaternion"));
    } else if (Object::cast_to<Node2D>(root)) {
        paths.push_back(NodePath(global_coordinates_ ? ".:global_position" : ".:position"));
        paths.push_back(NodePath(global_coordinates_ ? ".:global_rotation" : ".:rotation"));
    }
    if (Object::cast_to<CharacterBody2D>(root) || Object::cast_to<CharacterBody3D>(root)) {
        paths.push_back(NodePath(".:velocity"));
    }
    return paths;
}

void NetcodeSharedReplicator::_bind_methods()
{
    ADD_GROUP("Authority", "");
    NETCODE_PROPERTY(NetcodeSharedReplicator, owner_mode, Variant::INT, "owner_mode",
                     PROPERTY_HINT_ENUM, "Transaction,Player Attached,Dynamic,Master Client");
    BIND_ENUM_CONSTANT(TRANSACTION);
    BIND_ENUM_CONSTANT(PLAYER_ATTACHED);
    BIND_ENUM_CONSTANT(DYNAMIC);
    BIND_ENUM_CONSTANT(MASTER_CLIENT);
    ClassDB::bind_method(D_METHOD("want_authority", "want", "sample_interval_ticks"), &NetcodeSharedReplicator::want_authority, DEFVAL(0));
    ClassDB::bind_method(D_METHOD("is_proxy_changes_only_enabled"), &NetcodeSharedReplicator::is_proxy_changes_only_enabled);
    ClassDB::bind_method(D_METHOD("answer_authority", "requester", "approved"), &NetcodeSharedReplicator::answer_authority);
    ClassDB::bind_method(D_METHOD("reclaim_authority"), &NetcodeSharedReplicator::reclaim_authority);
    ADD_SIGNAL(MethodInfo("authority_requested", PropertyInfo(Variant::INT, "requester_id")));
    ADD_SIGNAL(MethodInfo("authority_response", PropertyInfo(Variant::BOOL, "accepted")));
}

bool NetcodeSharedReplicator::want_authority(bool want, int send_interval)
{
    auto* session = NetcodeSession::instance();
    if (send_interval < 0 || !session || !session->want_authority(get_object_id(), want)) return false;
    sampling_schedule_.set_tick_interval(uint32_t(send_interval));
    return true;
}

bool NetcodeSharedReplicator::answer_authority(int64_t requester, bool approved)
{
    if (game_.is_null() || authority_request_.is_empty() || int64_t(authority_request_["object"]) != get_object_id() ||
        int64_t(authority_request_["player"]) != requester || !game_->native_authority(get_object_id())) return false;
    const auto state = game_->routing_info(get_object_id(), false);
    if (state.get("epoch", -1) != authority_request_["epoch"] || !game_->answer(authority_request_, approved)) return false;
    authority_request_.clear();
    return true;
}

bool NetcodeSharedReplicator::reclaim_authority()
{
    return game_.is_valid() && game_->reclaim(get_object_id());
}

void NetcodeSharedReplicator::on_authority_event(const Dictionary& event)
{
    if (int(event["kind"]) == int(netcode::ScriptEventKind::Request)) {
        authority_request_ = event.duplicate();
        if (is_blocking_signals()) return;
        const StringName signal("authority_requested");
        const auto listeners = get_signal_connection_list(signal);
        const ObjectID self(get_instance_id());
        const auto game = game_;
        const auto object = get_object_id();
        const Variant requester = event["player"];
        const Variant source(this);
        bool voted = false, approved = false;
        for (int64_t i = 0; i < listeners.size(); ++i) {
            const Dictionary listener = listeners[i];
            const Callable callback = listener["callable"];
            const int flags = listener["flags"];
            if (flags & CONNECT_ONE_SHOT) disconnect(signal, callback);
        }
        for (int64_t i = 0; i < listeners.size(); ++i) {
            const Dictionary listener = listeners[i];
            const Callable callback = listener["callable"];
            if (!callback.is_valid()) continue;
            const int flags = listener["flags"];
            const auto unbound = callback.get_unbound_arguments_count();
            const bool append_source = (flags & CONNECT_APPEND_SOURCE_OBJECT) && unbound <= 1;
            // Godot inserts the source before the first argument removed by unbind().
            const bool source_first = append_source && unbound == 1;
            const Variant* args[]{ source_first ? &source : &requester, source_first ? &requester : &source };
            if (flags & CONNECT_DEFERRED) {
                if (append_source) callback.call_deferred(*args[0], *args[1]);
                else callback.call_deferred(requester);
            } else {
                GDExtensionCallError error{};
                Variant callable(callback), vote;
                callable.callp("call", args, append_source ? 2 : 1, vote, error);
                if (error.error == GDEXTENSION_CALL_OK && vote.get_type() == Variant::BOOL) {
                    voted = true;
                    approved |= bool(vote);
                }
            }
            if (!ObjectDB::get_instance(self) || game_ != game || get_object_id() != object || is_queued_for_deletion()) return;
        }
        if (voted && authority_request_ == event) answer_authority(requester, approved);
    } else {
        emit_signal("authority_response", int(event["status"]) == int(netcode::ClaimStatus::Granted));
    }
}

void NetcodeSpawner::_bind_methods()
{
    NETCODE_PROPERTY(NetcodeSpawner, spawn_path, Variant::NODE_PATH, "spawn_path");
    NETCODE_PROPERTY(NetcodeSpawner, spawnable_scenes, Variant::ARRAY, "spawnable_scenes",
                     PROPERTY_HINT_ARRAY_TYPE, "PackedScene");
    ClassDB::bind_method(D_METHOD("add_spawnable_scene", "scene"), &NetcodeSpawner::add_spawnable_scene);
    ClassDB::bind_method(D_METHOD("spawn", "scene", "pre_spawn"), &NetcodeSpawner::spawn,
                         DEFVAL(Ref<PackedScene>()), DEFVAL(Callable()));
    ClassDB::bind_method(D_METHOD("despawn", "node"), &NetcodeSpawner::despawn);
    ADD_SIGNAL(MethodInfo("spawned", PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_NODE_TYPE, "Node")));
    ADD_SIGNAL(MethodInfo("despawned", PropertyInfo(Variant::OBJECT, "node", PROPERTY_HINT_NODE_TYPE, "Node")));
    ADD_SIGNAL(MethodInfo("spawn_failed", PropertyInfo(Variant::OBJECT, "node"), PropertyInfo(Variant::STRING, "reason")));
}

bool NetcodeSpawner::add_spawnable_scene(const Ref<PackedScene>& scene)
{
    if (scene.is_null() || (is_inside_tree() && NetcodeSession::instance()->has_open_session())) {
        return false;
    }
    if (!scenes_.has(scene)) {
        scenes_.push_back(scene);
    }
    return true;
}

Node* NetcodeSpawner::spawn(const Ref<PackedScene>& scene, const Callable& pre_spawn)
{
    return NetcodeSession::instance()->spawn(this, scene, pre_spawn);
}

bool NetcodeSpawner::despawn(Node* actor)
{
    return NetcodeSession::instance()->despawn(this, actor);
}

void NetcodeSpawner::_notification(int what)
{
    if (Engine::get_singleton()->is_editor_hint()) return;
    auto* session = NetcodeSession::instance();
    if (!session) return;
    if (what == NOTIFICATION_ENTER_TREE) session->register_spawner(this);
    if (what == NOTIFICATION_EXIT_TREE) session->unregister_spawner(this);
}

NetcodeReplicator::~NetcodeReplicator()
{
    if (scene_binding_) scene_binding_->unbind();
}

Dictionary NetcodeReplicator::prepare_adapter()
{
    auto* root = replication_root();
    if (!root) return {};
    if (!scene_binding_) scene_binding_ = std::make_shared<NetcodeSceneBinding>(root, this);
    const auto binding = scene_binding_;
    return binding->definition();
}

bool NetcodeReplicator::bind_adapter(const Ref<NetcodeGame>& game, int64_t id)
{
    const bool requested = Object::cast_to<NetcodeSharedReplicator>(this) &&
                           config_.is_valid() && config_->get_apply_proxy_changes_only();
    if (!scene_binding_ || !scene_binding_->bind(game, id)) return false;
    proxy_changes_only_ = requested && scene_binding_->can_apply_changes();
    game_ = game;
    object_id_ = id;
    game->set_object_update_interval(id, update_interval_);
    return true;
}

bool NetcodeReplicator::adapter_uses_body() const
{
    return !scene_binding_ || scene_binding_->uses_body();
}

Array NetcodeReplicator::sample_adapter(const Ref<NetcodeGame>& game, Node* spawn_parent)
{
    const auto binding = scene_binding_;
    if (!binding) return {};
    if (game.is_valid()) binding->set_game(game);
    return binding->sample(UINT64_MAX, spawn_parent);
}

bool NetcodeReplicator::prime_adapter()
{
    return scene_binding_ && scene_binding_->prime_writer();
}

bool NetcodeReplicator::apply_adapter_model(const Array& fields)
{
    const auto binding = scene_binding_;
    return binding && binding->apply_model(fields);
}

bool NetcodeReplicator::apply_baseline()
{
    if (!object_id_) return false;
    const auto binding = scene_binding_;
    if (!binding) return false;
    const ObjectID self(get_instance_id());
    const auto game = game_;
    const auto object = object_id_;
    binding->step(0.0);
    return ObjectDB::get_instance(self) && scene_binding_ == binding && game_ == game &&
           object_id_ == object && binding->initialized();
}

bool NetcodeReplicator::has_authority() const
{
    return provisional_ || (object_id_ && game_.is_valid() && game_->native_authority(object_id_));
}

bool NetcodeReplicator::is_write_ready() const
{
    return object_id_ && scene_binding_ && scene_binding_->is_write_ready();
}

void NetcodeReplicator::unbind()
{
    if (auto* shared = Object::cast_to<NetcodeSharedReplicator>(this)) shared->authority_request_.clear();
    set_physics_process_internal(false);
    if (scene_binding_) scene_binding_->unbind();
    game_.unref();
    object_id_ = 0;
    provisional_ = false;
    last_authority_ = false;
    proxy_changes_only_ = false;
    spatial_key_ = 0;
}

void NetcodeReplicator::set_spatial_position_property(const StringName& property)
{
    spatial_position_property_ = property;
    if (scene_binding_) scene_binding_->set_spatial_position_property(property);
}

void NetcodeReplicator::_notification(int what)
{
    if (what == NOTIFICATION_EXIT_TREE) {
        unbind();
    } else if (what == NOTIFICATION_INTERNAL_PHYSICS_PROCESS && object_id_) {
        const ObjectID self(get_instance_id());
        const auto game = game_;
        const auto object = object_id_;
        const auto bound = [&] {
            return UtilityFunctions::is_instance_id_valid(self) && game_ == game && object_id_ == object &&
                   !is_queued_for_deletion();
        };
        const bool spatial_property = get_spatial_interest() && !spatial_position_property_.is_empty();
        const auto* session = spatial_property ? NetcodeSession::instance() : nullptr;
        const bool reuse_position = session && session->is_host() && !provisional_ && !sampling_schedule_.has_tick_interval() &&
            proxy_changes_only_ && scene_binding_ && scene_binding_->can_sample_spatial_position() &&
            game->native_authority(object);
        if (!reuse_position) {
            update_spatial_distribution();
            if (spatial_property && !bound()) return;
        }
        const bool applied_model = apply_model_frame();
        if (!bound()) return;
        bool unchanged_proxy = false;
        if (!applied_model) {
            using Result = NetcodeSceneBinding::ReceiveResult;
            auto direct_step = Result::Unavailable;
            if (proxy_changes_only_ && !provisional_ && !reuse_position && !sampling_schedule_.has_tick_interval() && scene_binding_) {
                const auto binding = scene_binding_;
                direct_step = binding->receive(true);
                if (direct_step == Result::PendingCreator) return;
                if (direct_step == Result::Writer) binding->step(0.0, nullptr, config_.ptr(), &sampling_schedule_, effective_sample_interval(), interpolation_time_);
                unchanged_proxy = direct_step == Result::Unchanged;
            }
            if (direct_step == Result::Unavailable) {
                if ((!reuse_position && game->pending_creator(object)) || (provisional_ && !game->native_authority(object))) return;
                if (provisional_) prime_adapter();
                provisional_ = false;
                const bool receive_only = proxy_changes_only_ && !reuse_position && !game->native_authority(object);
                if (const auto binding = scene_binding_) {
                    if (receive_only) unchanged_proxy = binding->receive(false) != Result::Applied;
                    else if (reuse_position) {
                        Variant position;
                        binding->step(0.0, &position, config_.ptr(), &sampling_schedule_, effective_sample_interval(), interpolation_time_);
                        if (!bound()) return;
                        update_spatial_distribution(position.get_type() != Variant::NIL ? &position : nullptr);
                    } else binding->step(binding->can_apply_changes() ? 0.0 : get_physics_process_delta_time(), nullptr, config_.ptr(), &sampling_schedule_, effective_sample_interval(), interpolation_time_);
                }
            }
            if (!unchanged_proxy && !bound()) return;
        }
        const bool authority = !unchanged_proxy && has_authority();
        if (authority != last_authority_) {
            last_authority_ = authority;
            emit_signal("authority_changed", authority);
        }
    }
}

uint64_t NetcodeReplicator::spatial_cell() const
{
    return NetcodeInterestArea::cell(replication_root(), spatial_position_property_);
}

void NetcodeReplicator::update_spatial_distribution(const Variant* sampled_position)
{
    if (!get_spatial_interest() || !object_id_) return;
    auto* session = NetcodeSession::instance();
    if (!session || !session->is_host()) return;
    const auto object = object_id_;
    const bool uses_property = !sampled_position && !spatial_position_property_.is_empty();
    const ObjectID self(uses_property ? get_instance_id() : 0);
    const auto game = uses_property ? game_ : Ref<NetcodeGame>();
    const auto cell = sampled_position ? NetcodeInterestArea::cell(*sampled_position) : spatial_cell();
    if (uses_property && (!UtilityFunctions::is_instance_id_valid(self) || game_ != game || object_id_ != object ||
                          is_queued_for_deletion())) return;
    if (cell == spatial_key_) return;
    if (game_->distribute_native_cell(object, cell, update_interval_)) spatial_key_ = cell;
}

#undef NETCODE_PROPERTY
