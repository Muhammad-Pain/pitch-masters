extends Node
## Match screenshots: attack, near touchline, far touchline, corner, defence.
func _ready() -> void:
	var app = PMApp.new()
	add_child(app)
	await get_tree().process_frame
	app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": 3})
	var m = app.get_current()
	for i in 110: await get_tree().physics_frame
	for s in [["near", Vector3(5, 0.14, 33.5)], ["far", Vector3(-10, 0.14, -33)], ["goal", Vector3(46, 0.14, 12)], ["mid", Vector3(0, 0.14, 0)], ["def", Vector3(-20, 0.14, 10)]]:
		for i in 90:
			m.debug_ball(s[1], Vector3.ZERO)
			if s[0] == "def": m.hud_hold("sprint", true)
			await get_tree().process_frame
		if s[0] == "mid":
			m.debug_give(8)
			m.hud_joy(Vector2(0.8, 0.5))
			for i in 25: await get_tree().process_frame
		if s[0] == "def":
			m.debug_give(17)
			for i in 20: await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("/home/claude/shots_cpp/act_%s.png" % s[0])
	var cam := Camera3D.new()
	add_child(cam)
	cam.fov = 28
	for k in ["close", "ball"]:
		var b: Vector3 = m.get_ball_pos() if k == "ball" else m.get_player_pos(m.get_ctrl(0))
		for i in 3:
			cam.make_current()
			if k == "ball": cam.look_at_from_position(b + Vector3(0.7, 0.5, 1.0), b)
			else: cam.look_at_from_position(b + Vector3(1.5, 1.5, 3.6), b + Vector3(0, 1.05, 0))
			await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("/home/claude/shots_cpp/act_%s.png" % k)
	get_tree().quit()
