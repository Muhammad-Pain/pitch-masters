extends Node
func _ready() -> void:
	var app = PMApp.new()
	add_child(app)
	await get_tree().process_frame
	app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": 3})
	var m = app.get_current()
	var cam := Camera3D.new()
	add_child(cam)
	cam.fov = 30
	for i in 40: await get_tree().physics_frame
	var shots := {"run": 45, "turn": 25, "slide": 18}
	for k in shots:
		m.hud_joy(Vector2(1, 0) if k != "turn" else Vector2(0, -1))
		if k == "slide": m.local_action("slide")
		for i in shots[k]:
			var g: int = m.get_ctrl(0)
			var p: Vector3 = m.get_player_pos(max(g, 0))
			cam.make_current()
			cam.look_at_from_position(p + Vector3(-3.0, 1.9, 6.0), p + Vector3(0, 0.9, 0))
			await get_tree().process_frame
		await RenderingServer.frame_post_draw
		get_viewport().get_texture().get_image().save_png("/home/claude/shots_cpp/act_%s.png" % k)
	get_tree().quit()
