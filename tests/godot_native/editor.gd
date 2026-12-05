@tool
extends EditorPlugin

func _enter_tree() -> void:
    _test.call_deferred()

func _test() -> void:
    var deadline := Time.get_ticks_msec() + 10000
    while not EditorInterface.get_edited_scene_root() and Time.get_ticks_msec() < deadline:
        await get_tree().process_frame
    var path := "res://orb.tscn"
    EditorInterface.open_scene_from_path(path)
    var replica: NetcodeSharedReplicator
    deadline = Time.get_ticks_msec() + 10000
    while not replica and Time.get_ticks_msec() < deadline:
        var scene := EditorInterface.get_edited_scene_root()
        if scene and scene.scene_file_path == path:
            replica = scene.get_node_or_null("Sync") as NetcodeSharedReplicator
        if not replica:
            await get_tree().process_frame
    if not replica:
        _fail("Open orb.tscn and find Sync")
        return
    var visible := func(key: StringName) -> bool:
        for property in replica.get_property_list():
            if property.name == key:
                return bool(property.usage & PROPERTY_USAGE_EDITOR)
        return false
    for mode in [NetcodeReplicator.INTEREST_GLOBAL, NetcodeReplicator.INTEREST_AREA, NetcodeReplicator.INTEREST_USER]:
        replica.interest_mode = mode
        if (visible.call(&"user_keys") != (mode == NetcodeReplicator.INTEREST_USER) or
            visible.call(&"spatial_position_property") != (mode == NetcodeReplicator.INTEREST_AREA) or
            visible.call(&"interest_destroy_on_exit") != (mode != NetcodeReplicator.INTEREST_GLOBAL)):
            _fail("Interest inspector options must match the active mode")
            return
    replica.interest_mode = NetcodeReplicator.INTEREST_GLOBAL
    if visible.call(&"root_global_coordinates"):
        _fail("Root coordinates hidden in None mode")
        return
    replica.root_replication_mode = NetcodeReplicator.AUTO
    if not visible.call(&"root_global_coordinates"):
        _fail("Ordinary Auto root exposes coordinate space")
        return
    replica.root_replication_mode = NetcodeReplicator.NONE
    EditorInterface.get_selection().add_node(replica)
    EditorInterface.edit_node(replica)
    var panel: Node
    deadline = Time.get_ticks_msec() + 10000
    while not panel and Time.get_ticks_msec() < deadline:
        for control in EditorInterface.get_base_control().find_children("*", "VBoxContainer", true, false):
            if control.is_visible_in_tree() and control is NetcodeFieldPanel and control.replica == replica:
                panel = control
                break
        if not panel:
            await get_tree().process_frame
    if not panel:
        _fail("Native Shared field panel")
        return
    panel.get_child(0).pressed.emit()
    await get_tree().process_frame
    var picker: ConfirmationDialog = panel.get_children().back()
    var choice := -1
    for row in picker.fields.item_count:
        if picker.fields.get_item_metadata(row) == ^":trail":
            choice = row
            break
    if choice == -1:
        _fail("Native trail picker")
        return
    picker.fields.select(choice)
    picker.fields.item_selected.emit(choice)
    picker.confirmed.emit()
    for step in 3: await get_tree().process_frame
    var config := replica.replication_config
    if config.properties != [^":value", ^":trail"]:
        _fail("Picked field stored in shared configuration")
        return
    panel._capacity(4, ^":trail")
    panel._mode(1, ^":trail")
    var manager := EditorInterface.get_editor_undo_redo()
    var history := manager.get_history_undo_redo(manager.get_object_history_id(replica))
    var interval := panel.get_node("Interval/Frames") as SpinBox
    if interval.value != 1 or config.sync_interval_frames != 1:
        _fail("Existing resource defaults to one physics frame")
        return
    interval.value = 4
    if config.sync_interval_frames != 4:
        _fail("Interval control updates the replication resource")
        return
    history.undo()
    await get_tree().process_frame
    if config.sync_interval_frames != 1 or interval.value != 1:
        _fail("Undo restores the interval and the control")
        return
    history.undo()
    if not config.smooth_properties.is_empty() or config.properties != [^":value", ^":trail"]:
        _fail("Undo interpolation")
        return
    history.undo()
    if not config.limits.is_empty():
        _fail("Undo capacity")
        return
    history.undo()
    if config.properties != [^":value"]:
        _fail("Undo selection preserves the earlier fields")
        return
    history.redo()
    history.redo()
    history.redo()
    history.redo()
    if config.smooth_properties != [^":trail"] or config.limits.get(^":trail", 0) != 4:
        _fail("Redo interpolation and capacity")
        return
    for step in 2: await get_tree().process_frame
    var rows: GridContainer = panel.get_node("Scroll/Rows")
    var field_interval: SpinBox
    for child in rows.get_children():
        if child is Label and child.text == ":value":
            field_interval = rows.get_child(child.get_index() + 1) as SpinBox
    if not field_interval or field_interval.value != 0:
        _fail("Existing field inherits the default interval")
        return
    field_interval.value = 2
    if config.property_sync_intervals.get(^".:value") != 2 or config.sync_interval_frames != 4:
        _fail("Field interval changes independently of the object default")
        return
    field_interval.value = 0
    if not config.property_sync_intervals.is_empty():
        _fail("Zero restores inheritance")
        return
    history.undo()
    if config.property_sync_intervals.get(^".:value") != 2:
        _fail("Undo restores the property override")
        return
    if ResourceSaver.save(config) != OK:
        _fail("Save shared resource")
        return
    var reopened := ResourceLoader.load(config.resource_path, "", ResourceLoader.CACHE_MODE_IGNORE) as NetcodeReplicationConfig
    if reopened.property_sync_intervals != config.property_sync_intervals:
        _fail("Reload field intervals")
        return
    if reopened.sample_interval != 4 or reopened.sync_interval_frames != 4 or reopened.properties != config.properties or reopened.limits != config.limits or reopened.smooth_properties != config.smooth_properties:
        _fail("Reload shared resource after editor change")
        return
    replica.replication_config = null
    interval.value = 3
    if not replica.replication_config or replica.replication_config.sync_interval_frames != 3:
        _fail("Setting an interval creates a missing resource")
        return
    history.undo()
    if replica.replication_config != null:
        _fail("Undo restores the unconfigured replicator")
        return
    print("NATIVE editor PASS")
    get_tree().quit()

func _fail(reason: String) -> void:
    push_error(reason)
    get_tree().quit(1)
