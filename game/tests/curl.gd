extends Node
## Where curled and normal shots cross the goal line (goalkeeper included).
func _ready() -> void:
	var app = PMApp.new()
	add_child(app)
	for i in 4: await get_tree().process_frame
	for kind in ["shoot", "finesse"]:
		var on := 0
		var goals := 0
		var txt := ""
		for i in 30:
			app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": i})
			var m = app.get_current()
			for k in 100: await get_tree().physics_frame
			var z: float = [-14.0, 0.0, 14.0][i % 3]
			m.debug_place(9, Vector3(35, 0, z))
			m.debug_give(9)
			for k in 3: await get_tree().physics_frame
			m.debug_action(kind, 0.8)
			var best := ""
			for k in 100:
				await get_tree().physics_frame
				var b: Vector3 = m.get_ball_pos()
				if b.x > 52.3:
					best = "%.1f/%.1f" % [b.z, b.y]
					if abs(b.z) < 3.66 and b.y < 2.44: on += 1
					break
			for k in 20: await get_tree().physics_frame
			if m.get_score()[0] > 0: goals += 1
			txt += (best if best != "" else "x") + " "
		print(kind, " crossed inside ", on, "/30 goals ", goals, "\n  ", txt)
	get_tree().quit()
