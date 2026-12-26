extends Node
## Beauty shots for checking the look of a renderer: --rendering-method forward_plus|gl_compatibility --fixed-fps 60 -- <prefix>
## 3D is switched off between shots: there is no GPU here.
var app
var out := "/home/claude/shots_cpp/"

func snap(name: String) -> void:
	get_viewport().disable_3d = false
	for i in 3: await RenderingServer.frame_post_draw
	get_viewport().get_texture().get_image().save_png(out + name + ".png")
	print(name, " ", Time.get_ticks_msec())
	get_viewport().disable_3d = true

func _ready() -> void:
	if OS.get_environment("PM_OUT") != "": out = OS.get_environment("PM_OUT") + "/"
	var a := OS.get_cmdline_user_args()
	var pre: String = a[0] if a.size() > 0 else "look"
	app = PMApp.new()
	add_child(app)
	print("GPU ", RenderingServer.get_video_adapter_name(), " method ", RenderingServer.get_current_rendering_method())
	get_viewport().disable_3d = true
	for i in 30: await get_tree().process_frame
	app.show_screen("menu", {})
	for i in 60: await get_tree().process_frame
	for c in app.get_current().get_children():
		if c is ColorRect: c.hide()
	await snap(pre + "_menu")
	app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": 3, "rain": OS.get_environment("PM_RAIN") != ""})
	for i in 420: await get_tree().process_frame
	var m = app.get_current()
	await snap(pre + "_match")
	var cam := Camera3D.new()
	add_child(cam)
	var b: Vector3 = m.get_ball_pos()
	cam.fov = 32
	cam.position = b + Vector3(1.5, 1.0, 5.5)
	cam.look_at(b + Vector3(0, 0.9, 0))
	cam.make_current()
	await snap(pre + "_close")
	cam.fov = 60
	cam.position = Vector3(-30, 7, 24)
	cam.look_at(Vector3(20, 6, -14))
	await snap(pre + "_bowl")
	get_tree().quit()
