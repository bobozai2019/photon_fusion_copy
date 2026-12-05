#include "state/layout.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace netcode {
namespace {

constexpr const char* axes_2d[] = {"x", "y", "angle", "sx", "sy"};
constexpr const char* axes_3d[] = {"x", "y", "z", "rx", "ry", "rz", "sx", "sy", "sz"};

bool valid_id(unsigned value)
{
    return value > 0 && value <= std::numeric_limits<std::uint16_t>::max();
}

bool read_interval(std::istream& entry, std::uint32_t& frames) {
    std::string option, trailing;
    if (!(entry >> option)) return true;
    constexpr std::string_view prefix = "sync_interval_frames=";
    if (option.compare(0, prefix.size(), prefix) != 0 || (entry >> trailing)) return false;
    const auto* end = option.data() + option.size();
    const auto parsed = std::from_chars(option.data() + prefix.size(), end, frames);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

}

bool FieldSamplingSchedule::configure(ObjectId object, std::uint64_t frame, std::uint32_t default_frames,
                                      const std::vector<std::uint32_t>& field_intervals, bool new_binding) {
    if (!default_frames || field_intervals.size() > 64) return false;
    groups_.clear();
    if (new_binding) last_sample_tick_.reset();
    for (std::size_t i = 0; i < field_intervals.size(); ++i) {
        const auto interval = field_intervals[i] ? field_intervals[i] : default_frames;
        const auto bit = std::uint64_t{1} << i;
        const auto group = std::find_if(groups_.begin(), groups_.end(),
                                        [interval](const Group& item) { return item.interval == interval; });
        if (group != groups_.end()) {
            group->mask |= bit;
        } else {
            const auto wait = (std::uint64_t(object % interval) + interval - frame % interval) % interval;
            // Unsigned elapsed time also works when the initial previous frame precedes frame zero.
            groups_.push_back({interval, frame - (interval - wait), bit});
        }
    }
    return true;
}

std::uint64_t FieldSamplingSchedule::take_due(std::uint64_t frame) {
    std::uint64_t mask = 0;
    for (auto& group : groups_) {
        if (frame - group.previous_frame < group.interval) continue;
        group.previous_frame = frame;
        mask |= group.mask;
    }
    return mask;
}

void FieldSamplingSchedule::set_tick_interval(Tick interval) {
    if (interval <= 1) last_sample_tick_.reset();
    tick_interval_ = interval;
}

std::uint64_t FieldSamplingSchedule::take_due(std::uint64_t frame, Tick tick) {
    if (has_tick_interval() && last_sample_tick_ && tick - *last_sample_tick_ < tick_interval_) return 0;
    const auto mask = take_due(frame);
    if (mask && has_tick_interval()) last_sample_tick_ = tick;
    return mask;
}

FieldSamplingSchedule ReplicationLayout::sampling_schedule(SchemaId id, ObjectId object, std::uint64_t frame) const {
    std::vector<std::uint32_t> intervals;
    for (const auto& field : bindings(id)) intervals.push_back(field.sync_interval_frames);
    FieldSamplingSchedule schedule;
    if (!schedule.configure(object, frame, default_intervals_.at(id), intervals))
        throw std::logic_error("Invalid sampling layout");
    return schedule;
}

ReplicationLayout::ReplicationLayout(const std::filesystem::path& path)
{
    std::ifstream stream(path);
    if (!stream) throw std::runtime_error("Cannot open replication config: " + path.string());
    parse(stream);
}

ReplicationLayout::ReplicationLayout(std::istream& stream)
{
    parse(stream);
}

void ReplicationLayout::parse(std::istream& stream)
{
    Schema current{};
    const auto commit = [&] {
        if (current.id && !schemas_.add(current)) {
            throw std::runtime_error("Invalid or duplicate schema " + std::to_string(current.id));
        }
    };
    unsigned line_number = 0;
    for (std::string line; std::getline(stream, line);) {
        ++line_number;
        line = line.substr(0, line.find('#'));
        std::istringstream entry(line);
        std::string kind, target, property;
        unsigned id, version;
        const auto invalid = [&] {
            return std::runtime_error("Invalid replication config line " + std::to_string(line_number));
        };
        if (!(entry >> kind)) continue;
        if (kind == "schema") {
            commit();
            auto interval = FieldSamplingSchedule::default_interval_frames;
            if (!(entry >> id >> version >> property) || !valid_id(id) || !valid_id(version) ||
                !read_interval(entry, interval) || !interval) throw invalid();
            current = {static_cast<SchemaId>(id), static_cast<std::uint16_t>(version), {}};
            default_intervals_[current.id] = interval;
            continue;
        }
        if (!current.id || !(entry >> id >> target) || !valid_id(id)) throw invalid();
        std::uint32_t interval = 0;
        const auto add = [&](unsigned field, FieldType type, const std::string& name, bool transform, unsigned limit = 0) {
            if (!valid_id(field)) throw invalid();
            if (limit > UINT16_MAX) throw invalid();
            const Field definition{static_cast<FieldId>(field), type, static_cast<std::uint16_t>(limit)};
            current.fields.push_back(definition);
            bindings_[current.id].push_back({definition, target, name, transform, interval});
        };
        if (kind == "transform2") {
            if (!read_interval(entry, interval)) throw invalid();
            for (const auto* axis : axes_2d) add(id++, FieldType::Float, axis, true);
        } else if (kind == "transform3") {
            if (!read_interval(entry, interval)) throw invalid();
            for (const auto* axis : axes_3d) add(id++, FieldType::Float, axis, true);
        } else {
            static const std::map<std::string, FieldType> types{
                {"float", FieldType::Float}, {"flag", FieldType::Flag}, {"int", FieldType::Int},
                {"vec2", FieldType::Vec2}, {"vec3", FieldType::Vec3}, {"quat", FieldType::Quat},
                {"string", FieldType::String}, {"int_array", FieldType::IntList}, {"float_array", FieldType::FloatList},
                {"vec4",FieldType::Vec4},{"color",FieldType::Color4},{"object_ref",FieldType::Reference},
                {"bytes",FieldType::ByteArray},{"vec2_array",FieldType::Vec2List},{"int_map",FieldType::IntDictionary},
                {"int_list",FieldType::LinkedInts}};
            auto type = types.find(kind);
            if (type == types.end() || !(entry >> property)) throw invalid();
            unsigned limit = 0;
            if (!field_capacity({0,type->second,0}) && (!(entry >> limit) || !limit)) throw invalid();
            if (!read_interval(entry, interval)) throw invalid();
            add(id, type->second, property, false, limit);
        }
    }
    commit();
}

}
