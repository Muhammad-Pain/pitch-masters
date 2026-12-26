extends Node
## Keyboard / gamepad in menus, remapping, feint, curled shot, intro, half-time and rain. PM_DESK=1, --fixed-fps 60.
var app
var out := "/home/claude/shots_cpp/"
var bad := 0
var shots := true

func snap(name: String) -> void:
	if not shots or (OS.get_environment("PM_ONLY") != "" and not name in OS.get_environment("PM_ONLY").split(",")): return
	get_viewport().disable_3d = false
	for i in 2: await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(out + name + ".png")
	get_viewport().disable_3d = true

func frames(n: int) -> void:
	for i in n: await get_tree().process_frame

func key(c: int, on: bool) -> void:
	var e := InputEventKey.new()
	e.physical_keycode = c
	e.keycode = c
	e.pressed = on
	Input.parse_input_event(e)

func tap(c: int) -> void:
	key(c, true)
	await frames(3)
	key(c, false)
	await frames(2)

func pad(b: int) -> void:
	for on in [true, false]:
		var e := InputEventJoypadButton.new()
		e.button_index = b
		e.pressed = on
		Input.parse_input_event(e)
		await frames(3)

func check(ok: bool, what: String) -> void:
	print(("ok   " if ok else "FAIL ") + what)
	if not ok: bad += 1

func _ready() -> void:
	shots = DisplayServer.get_name() != "headless"
	app = PMApp.new()
	add_child(app)
	get_viewport().disable_3d = true
	await frames(5)
	await pad(JOY_BUTTON_A)
	await frames(10)
	check(app.get_current().get_class() == "PMMainMenu", "gamepad A starts")
	await frames(40)
	await pad(JOY_BUTTON_B) # closes the daily gift, if it is open
	await frames(5)
	await tap(KEY_DOWN)
	await tap(KEY_DOWN)
	await snap("ctl_nav")
	app.show_screen("settings", {})
	await frames(20)
	await snap("ctl_set0")
	await tap(KEY_DOWN)
	await tap(KEY_RIGHT)
	await tap(KEY_ENTER)
	await frames(10)
	await snap("ctl_set1")
	# third tab with the gamepad
	for t in [1, 2, 3]:
		app.show_screen("settings", {"tab": t})
		await frames(20)
		await snap("ctl_tab%d" % t)
		await frames(3)
	# remap: pass (J) <-> G through the real dialog
	app.show_screen("settings", {"tab": 1})
	await frames(20)
	var btn = null
	for b in app.get_current().find_children("*", "Button", true, false):
		if b.text.begins_with("Вернуть"): b.emit_signal("pressed")
	await frames(6)
	for b in app.get_current().find_children("*", "Button", true, false):
		if b.text == "J": btn = b
	check(btn != null, "key J is shown")
	btn.emit_signal("pressed")
	await frames(10)
	await snap("ctl_ask")
	await tap(KEY_G)
	await frames(5)
	var has_g := false
	for b in app.get_current().find_children("*", "Button", true, false):
		if b.text == "G": has_g = true
	check(has_g, "pass is on G now")
	await tap(KEY_ESCAPE)
	await frames(5)
	check(app.get_current().get_class() == "PMMainMenu", "Esc goes back")
	# intro
	app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": 3, "intro": true, "rain": true})
	var m = app.get_current()
	await frames(110)
	await snap("ctl_intro1")
	await frames(170)
	await snap("ctl_intro2")
	check(m.in_intro(), "intro runs")
	await tap(KEY_SPACE)
	await frames(60)
	check(not m.in_intro(), "intro can be skipped")
	await frames(120)
	await snap("ctl_rain")
	# pass with the new key
	var p0: int = m.get_dbg()["passes"]
	for i in 12:
		m.debug_give(8)
		await frames(8)
		await tap(KEY_G)
		await frames(20)
	check(m.get_dbg()["passes"] > p0 + 6, "G passes: %d" % (m.get_dbg()["passes"] - p0))
	for i in 6:
		m.debug_give(8)
		await frames(6)
		if i % 2 == 0: await tap(KEY_U)
		else: await pad(JOY_BUTTON_LEFT_SHOULDER)
		await frames(80)
	check(int(m.get_dbg().get("feints", 0)) >= 3, "feints: %d" % int(m.get_dbg().get("feints", 0)))
	# curled shots: count how many go in or near the goal and how much they bend
	var bend := 0.0
	var on_target := 0
	for i in 8:
		m.debug_give(9)
		var gid: int = m.get_ctrl(0)
		await frames(4)
		m.debug_ball(Vector3(33, 0.14, 12 if i % 2 == 0 else -12), Vector3.ZERO)
		m.debug_give(9)
		await frames(2)
		key(KEY_E, true)
		key(KEY_K, true)
		await frames(26)
		key(KEY_K, false)
		key(KEY_E, false)
		var a: Vector3 = m.get_ball_pos()
		await frames(2)
		var d0: Vector3 = (m.get_ball_pos() - a)
		var far := 0.0
		for f in 90:
			await get_tree().process_frame
			var b: Vector3 = m.get_ball_pos()
			far = max(far, abs((b - a).cross(d0.normalized()).y))
			if b.x > 52.4:
				if abs(b.z) < 3.8 and b.y < 2.5: on_target += 1
				break
		bend += far
		await frames(260 if m.get_state() == 2 else 30)
		if m.get_state() == 2: await tap(KEY_SPACE)
	print("curled shots: on target ", on_target, "/8, average bend ", bend / 8.0, " m")
	m.force_halftime()
	await frames(150)
	await snap("ctl_half")
	# pause window with the gamepad
	await frames(200)
	await pad(JOY_BUTTON_START)
	await frames(6)
	await pad(JOY_BUTTON_DPAD_DOWN)
	await pad(JOY_BUTTON_DPAD_DOWN)
	await snap("ctl_pause")
	await pad(JOY_BUTTON_B)
	await frames(6)
	check(m.find_children("*", "PMHud", true, false)[0].get_child_count() == 0, "B closes the pause")
	print("CTL TEST ", "OK" if bad == 0 else "FAILED")
	get_tree().quit(bad)
