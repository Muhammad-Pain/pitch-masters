extends Node
## Saves every material the game creates in code to assets/bake, so that the export can compile their
## shaders in advance (shader baker). Run with a window and the forward_plus renderer before the export.
const DIR := "res://assets/bake/"
var seen := {}

func take(m: Material) -> void:
	if m == null: return
	var key := ""
	var c: Material = m.duplicate()
	if m is ShaderMaterial:
		key = m.shader.code
		c = ShaderMaterial.new()
		c.shader = Shader.new()
		c.shader.code = m.shader.code
	elif m is BaseMaterial3D:
		for p in m.get_property_list():
			if p.usage & PROPERTY_USAGE_STORAGE == 0: continue
			var v = m.get(p.name)
			if v is Texture2D:
				c.set(p.name, PlaceholderTexture2D.new())
				key += p.name
			elif typeof(v) in [TYPE_BOOL, TYPE_INT]:
				key += "%s=%s;" % [p.name, v]
	else: return
	if seen.has(key): return
	seen[key] = true
	ResourceSaver.save(c, DIR + "m%d.tres" % seen.size())

func walk(n: Node) -> void:
	if n is GeometryInstance3D:
		take(n.material_override)
		take(n.material_overlay)
	if n is MeshInstance3D and n.mesh:
		for i in n.mesh.get_surface_count():
			take(n.get_surface_override_material(i))
			take(n.mesh.surface_get_material(i))
	if n is CPUParticles3D and n.mesh: take(n.mesh.surface_get_material(0))
	for c in n.get_children(true): walk(c)

func _ready() -> void:
	DirAccess.make_dir_recursive_absolute(DIR)
	var app = PMApp.new()
	add_child(app)
	for i in 5: await get_tree().process_frame
	app.show_screen("menu", {})
	for i in 5: await get_tree().process_frame
	walk(app)
	app.show_screen("match", {"mode": "quick", "minutes": 4, "seed": 3, "rain": true})
	for i in 100: await get_tree().process_frame
	app.get_current().debug_goal(0)
	for i in 60:
		await get_tree().process_frame
		walk(app)
	print("BAKE materials ", seen.size(), " method ", RenderingServer.get_current_rendering_method())
	get_tree().quit()
