extends Node
## Desktop controls: real key events drive a match (PM_DESK=1 on Linux). PM_OUT = screenshot folder.
var app
var out := "/home/claude/shots_cpp/"
var bad := 0
var soft := false # no GPU: draw only the frames that are saved (needs --fixed-fps 60)

func snap(name: String) -> void:
	RenderingServer.render_loop_enabled = true
	for i in 3: await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(out + name + ".png")
	RenderingServer.render_loop_enabled = not soft

func key(c: Key, on: bool) -> void:
	var e := InputEventKey.new()
	e.physical_keycode = c
	e.keycode = c
	e.pressed = on
	Input.parse_input_event(e)

func tap(c: Key) -> void:
	key(c, true)
	for i in 4: await get_tree().process_frame
	key(c, false)
	await get_tree().process_frame

func check(ok: bool, what: String) -> void:
	print(("ok   " if ok else "FAIL ") + what)
	if not ok: bad += 1

func _ready() -> void:
	if OS.get_environment("PM_OUT") != "": out = OS.get_environment("PM_OUT") + "/"
	DirAccess.make_dir_recursive_absolute(out)
	soft = OS.get_environment("PM_DESK") != ""
	print("GPU ", RenderingServer.get_video_adapter_name(), " | ", RenderingServer.get_video_adapter_api_version(), " | window ", DisplayServer.window_get_size(), " screen ", DisplayServer.screen_get_size())
	app = PMApp.new()
	add_child(app)
	RenderingServer.render_loop_enabled = not soft
	for i in 20: await get_tree().process_frame
	await get_tree().create_timer(0.8).timeout
	print("usable ", DisplayServer.screen_get_usable_rect(), " pos ", DisplayServer.window_get_position())
	print("window after start ", DisplayServer.window_get_size(), " 3d scale ", get_viewport().scaling_3d_scale)
	await tap(KEY_ENTER)
	for i in 40: await get_tree().process_frame
	await snap("desk_menu")
	app.show_screen("settings", {})
	for i in 20: await get_tree().process_frame
	await snap("desk_settings")
	await tap(KEY_ESCAPE)
	for i in 5: await get_tree().process_frame
	check(app.get_current().get_class() == "PMMainMenu", "Esc leaves settings: " + app.get_current().get_class())
	app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": 3})
	for i in 90: await get_tree().process_frame
	var m = app.get_current()
	var t0 := Time.get_ticks_msec()
	var kicks := 0
	for k in 14:
		key(KEY_D, true)
		key(KEY_SPACE, true)
		for i in 25: await get_tree().process_frame
		key(KEY_SPACE, false)
		await tap([KEY_J, KEY_L, KEY_I, KEY_J][k % 4])
		if k == 3: await snap("desk_match")
	key(KEY_K, true)
	for i in 20: await get_tree().process_frame
	await snap("desk_shoot")
	key(KEY_K, false)
	key(KEY_D, false)
	print("fps in match ", 420000.0 / max(1, Time.get_ticks_msec() - t0), " (rough)")
	await tap(KEY_ESCAPE)
	for i in 10: await get_tree().process_frame
	await snap("desk_pause")
	var p0: Vector3 = m.ball_position() if m.has_method("ball_position") else Vector3()
	var c0: String = m.clock_text() if m.has_method("clock_text") else ""
	await tap(KEY_ESCAPE)
	for i in 60: await get_tree().process_frame
	var hud = null
	for c in m.find_children("*", "PMHud", true, false): hud = c
	check(hud != null and hud.get_child_count() == 0, "Esc closes the pause window")
	print("DESK TEST ", "OK" if bad == 0 else "FAILED")
	get_tree().quit(bad)
