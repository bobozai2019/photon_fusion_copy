#pragma once

#include "state/replication.hpp"

#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>

namespace netcode {

struct FieldBinding {
    Field field;
    std::string path;
    std::string property;
    bool transform;
    std::uint32_t sync_interval_frames = 0; // Zero inherits the object's default.
};

// Local capture policy. Frame and optional simulation-tick intervals use separate clocks.
class FieldSamplingSchedule {
public:
    static constexpr std::uint32_t default_interval_frames = 1;
    // Slots use schema order. Pass one zero per inherited field. In-place field edits
    // can preserve the object's tick gate; a new binding or grant starts a new gate.
    bool configure(ObjectId object, std::uint64_t frame, std::uint32_t default_frames,
                   const std::vector<std::uint32_t>& field_intervals, bool new_binding = true);
    std::uint64_t take_due(std::uint64_t frame);
    std::uint64_t take_due(std::uint64_t frame, Tick tick);
    void set_tick_interval(Tick interval);
    bool has_tick_interval() const { return tick_interval_ > 1; }

private:
    struct Group {
        std::uint32_t interval;
        std::uint64_t previous_frame;
        std::uint64_t mask;
    };
    std::vector<Group> groups_;
    Tick tick_interval_ = 0;
    std::optional<Tick> last_sample_tick_;
};

class ReplicationLayout {
public:
    explicit ReplicationLayout(const std::filesystem::path& path);
    explicit ReplicationLayout(std::istream& stream);
    const Schemas& schemas() const { return schemas_; }
    const std::vector<FieldBinding>& bindings(SchemaId id) const { return bindings_.at(id); }
    FieldSamplingSchedule sampling_schedule(SchemaId id, ObjectId object, std::uint64_t frame) const;

private:
    void parse(std::istream& stream);
    Schemas schemas_;
    std::map<SchemaId, std::vector<FieldBinding>> bindings_;
    std::map<SchemaId, std::uint32_t> default_intervals_;
};

}
