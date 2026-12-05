extends SceneTree

class WriterPanel extends "res://sync/switch_panel.gd":
    var change_later := false
    var observe_model := false
    var model_ready := false
    @export var first := 0:
        set(next):
            first = next
            if observe_model: model_ready = get_node("Network/Sync").is_write_ready()
            if change_later and next == 0: later = 91
    @export var later := 0

class Sync extends "res://addons/netcode/scene_replicator.gd":
    var installs := 0
    func _before_apply(baseline: bool) -> void:
        if baseline: installs += 1

func _initialize() -> void:
    run.call_deferred()

func run() -> void:
    var preview := load("res://sync/sync_preview.tscn").instantiate() as Control
    for path in ["Host/Panel", "Guest/Panel"]:
        var panel := preview.get_node(path)
        panel.set_script(WriterPanel)
        var sync := panel.get_node("Network/Sync")
        sync.set_script(Sync)
        sync.root_path = ^"../.."
        sync.root_mode = 0
        sync.properties.assign([^":score", ^":first", ^":later"])
        sync.client_writable.assign([^":score"])
        sync.property_sync_intervals.assign({^":score": 120})
    root.add_child(preview)
    var host := preview.get_node("Host/Panel") as WriterPanel
    var guest := preview.get_node("Guest/Panel") as WriterPanel
    var writer := host.get_node("Network/Sync") as Sync
    var replica := guest.get_node("Network/Sync") as Sync
    for i in 300:
        await physics_frame
        if writer.is_write_ready() and replica.initialized: break
    for i in 8: await physics_frame
    if not writer.is_write_ready() or writer.installs != 1:
        push_error("Custom hook installed %d baselines, ready=%s" % [writer.installs, writer.is_write_ready()])
        quit(1)
        return
    var model := writer.sample_fields()
    host.first = 7
    host.observe_model = true
    if not writer.apply_native_model(model) or not host.model_ready or host.first != 0:
        push_error("Model setter lost established write readiness")
        quit(1)
        return
    preview.get_node("%Claim").pressed.emit()
    for i in 300:
        await physics_frame
        if replica.is_write_ready(): break
    if not replica.is_write_ready():
        push_error("Guest writer did not acquire its baseline")
        quit(1)
        return
    replica.set_physics_process(false)
    guest.score = 77
    guest.change_later = true
    var first := replica.field_paths().find(^".:first")
    var later := replica.field_paths().find(^".:later")
    if first < 0 or later <= first:
        push_error("Unexpected field layout")
        quit(1)
        return
    for mask in [(1 << first) | (1 << later), 1 << first]:
        guest.first = 42
        replica._sync_due_properties(mask)
        if guest.first != 0 or guest.later != 0 or guest.score != 77:
            push_error("Partial correction left first=%d later=%d writable=%d" % [guest.first, guest.later, guest.score])
            quit(1)
            return
    print("LEGACY WRITER PASS ", NetcodeGame.sdk_build_id())
    quit(0)
