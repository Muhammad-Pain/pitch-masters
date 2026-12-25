extends Node
## Measures the controls: pass completion to feet, time to win the ball with PRESSING, throw-ins, keeper.
var app
var m
func st(n: int) -> void:
	for i in n: await get_tree().physics_frame
func fresh(sd: int) -> void:
	app.show_screen("match", {"mode": "quick", "minutes": 8, "seed": sd})
	m = app.get_current()
	await st(100)
func _ready() -> void:
	app = PMApp.new()
	add_child(app)
	await get_tree().process_frame
	for kind in ["pass", "through"]:
		var ok := 0; var bad := 0; var out := 0
		for k in 60:
			if k % 12 == 0: await fresh(k + 1)
			var g := 3 + k % 8
			if m.get_state() != 1: await st(60); if m.get_state() != 1: await fresh(k + 100)
			m.debug_give(g); await st(12)
			if m.get_holder() != g: continue
			var a := randf() * TAU
			m.hud_joy(Vector2(cos(a), sin(a)))
			await st(6)
			m.hud_press(kind); m.hud_release(kind)
			var r := -1
			for i in 260:
				await get_tree().physics_frame
				if m.get_state() != 1: break
				if m.get_holder() >= 0 and m.get_holder() != g: r = m.get_holder(); break
			if r < 0: out += 1
			elif r < 11: ok += 1
			else: bad += 1
			m.hud_joy(Vector2.ZERO)
		print("CTRL %s ok=%d lost=%d none=%d" % [kind, ok, bad, out])
	var times := []
	for k in 24:
		if k % 8 == 0: await fresh(k + 300)
		if m.get_state() != 1: await fresh(k + 400)
		m.debug_give(15 + k % 6); await st(5)
		m.hud_hold("sprint", true)
		var t := 0; var won := false
		while t < 720 and m.get_state() == 1:
			await get_tree().physics_frame
			t += 1
			if m.get_holder() >= 0 and m.get_holder() < 11: won = true; break
		m.hud_hold("sprint", false)
		times.append(snappedf(t / 60.0, 0.1) if won else -1.0)
		await st(10)
	times.sort()
	print("CTRL press seconds: ", times)
	# throw-ins along the line must not loop
	await fresh(77)
	m.toggle_auto()
	var outs := 0; var prev := 1; var longest := 0; var run := 0
	for k in 14:
		m.debug_ball(Vector3(-40 + k * 6, 0.2, 33.9 * (1 if k % 2 == 0 else -1)), Vector3(0, 0, 9 * (1 if k % 2 == 0 else -1)))
		run = 0
		for i in 720:
			await get_tree().physics_frame
			var s: int = m.get_state()
			if s != prev and s == 3: run += 1
			prev = s
		longest = max(longest, run)
	print("CTRL throw-ins: max whistles in 12 s = ", longest, " state list ok")
	m.toggle_auto()
	# keeper: receives a back pass and plays it out
	await fresh(88)
	m.debug_give(0); await st(20)
	print("CTRL keeper ctrl=", m.get_ctrl(0), " has=", m.local_has_ball())
	m.hud_press("pass"); m.hud_release("pass"); await st(100)
	print("CTRL after keeper pass holder=", m.get_holder())
	get_tree().quit()
