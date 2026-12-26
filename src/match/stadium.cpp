#include "stadium.h"
#include <godot_cpp/classes/gradient_texture2d.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include "../game_data.h"
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/shader.hpp>

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/label3d.hpp>
#include <godot_cpp/classes/panorama_sky_material.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/torus_mesh.hpp>
#include <godot_cpp/classes/world_environment.hpp>

using namespace godot;

namespace pm {
namespace stadium {

static Ref<Texture2D> tex(const char *n) { return ResourceLoader::get_singleton()->load(String("res://assets/tex/") + n + ".png"); }

Ref<StandardMaterial3D> mat(Color c, bool unshaded, float emission) {
	Ref<StandardMaterial3D> m;
	m.instantiate();
	m->set_albedo(c);
	m->set_roughness(0.9f);
	if (unshaded) m->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	if (emission > 0.f) {
		m->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
		m->set_emission(c);
		m->set_emission_energy_multiplier(emission);
	}
	return m;
}

MeshInstance3D *mesh(Node3D *root, const Ref<Mesh> &m, const Ref<Material> &mt, Vector3 pos, Vector3 rot) {
	MeshInstance3D *mi = memnew(MeshInstance3D);
	mi->set_mesh(m);
	mi->set_material_override(mt);
	mi->set_position(pos);
	mi->set_rotation(rot);
	mi->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	root->add_child(mi);
	return mi;
}

MeshInstance3D *box(Node3D *root, Vector3 size, Vector3 pos, const Ref<Material> &m, Vector3 rot) {
	Ref<BoxMesh> b;
	b.instantiate();
	b->set_size(size);
	return mesh(root, b, m, pos, rot);
}

static Ref<CylinderMesh> cyl(float r, float h, int seg = 12) {
	Ref<CylinderMesh> c;
	c.instantiate();
	c->set_top_radius(r);
	c->set_bottom_radius(r);
	c->set_height(h);
	c->set_radial_segments(seg);
	c->set_rings(1);
	return c;
}

static bool g_rain = false;
void set_rain(bool on) { g_rain = on; }
bool is_raining() { return g_rain; }

// Four banks of floodlights, one per corner: every player throws the star of soft shadows of a night match
static void floodlights(Node3D *root, int q) {
	const float yaw[4] = { 38.f, 142.f, 218.f, 322.f };
	const float e[4] = { 0.86f, 0.24f, 0.20f, 0.34f };
	const Color c[4] = { Color(1.f, 0.985f, 0.95f), Color(0.86f, 0.92f, 1.f), Color(0.86f, 0.92f, 1.f), Color(1.f, 0.98f, 0.94f) };
	for (int i = 0; i < 4; i++) {
		DirectionalLight3D *l = memnew(DirectionalLight3D);
		l->set_rotation_degrees(Vector3(-46, yaw[i], 0));
		l->set_param(Light3D::PARAM_ENERGY, e[i]);
		l->set_param(Light3D::PARAM_SPECULAR, 0.8f);
		l->set_color(c[i]);
		l->set_shadow(q >= 2 || i == 0);
		l->set_shadow_mode(DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS);
		l->set_param(Light3D::PARAM_SHADOW_MAX_DISTANCE, 80.f);
		l->set_param(Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, 0.42f);
		l->set_param(Light3D::PARAM_SHADOW_BLUR, 1.6f);
		l->set_param(Light3D::PARAM_SHADOW_NORMAL_BIAS, 1.2f);
		l->set_param(Light3D::PARAM_SHADOW_OPACITY, 0.92f);
		root->add_child(l);
	}
}

static void environment(Node3D *root) {
	Ref<Environment> env;
	env.instantiate();
	Ref<Sky> sky;
	sky.instantiate();
	Ref<PanoramaSkyMaterial> sm;
	sm.instantiate();
	sm->set_panorama(tex("sky"));
	sky->set_material(sm);
	env->set_background(Environment::BG_SKY);
	env->set_sky(sky);
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(Color::html("a9b9e6"));
	env->set_ambient_light_energy(0.40f);
	env->set_tonemapper(Environment::TONE_MAPPER_FILMIC);
	env->set_tonemap_exposure(0.90f);
	// no glow / colour adjustments: on phones the GL Compatibility renderer may skip the post-process
	// pass, so the look must come from lighting + tonemapping only to match on every device
	env->set_adjustment_enabled(false);
	env->set_glow_enabled(false);
	bool fx = GameData::get().gfx_fx();
	if (GameData::rd()) {
		// desktop renderer: post-processing is always there, so bloom and grading are safe
		env->set_ambient_light_energy(0.24f);
		env->set_tonemap_exposure(0.92f);
		env->set_adjustment_enabled(true);
		env->set_adjustment_contrast(1.14f);
		env->set_adjustment_saturation(1.04f);
		if (fx) {
			env->set_glow_enabled(true);
			env->set_glow_intensity(0.55f);
			env->set_glow_strength(0.95f);
			env->set_glow_bloom(0.02f);
			env->set_glow_blend_mode(Environment::GLOW_BLEND_MODE_SCREEN);
			env->set_glow_hdr_bleed_threshold(0.92f);
			env->set_ssao_enabled(true);
			env->set_ssao_radius(0.9f);
			env->set_ssao_intensity(2.2f);
			env->set_ssao_direct_light_affect(0.18f);
			// thin haze under the lights, thicker in the rain
			env->set_fog_enabled(true);
			env->set_fog_light_color(Color(0.50f, 0.58f, 0.78f));
			env->set_fog_light_energy(0.55f);
			env->set_fog_density(g_rain ? 0.0030f : 0.0008f);
			env->set_fog_sky_affect(g_rain ? 0.35f : 0.08f);
		}
	}
	WorldEnvironment *we = memnew(WorldEnvironment);
	we->set_environment(env);
	root->add_child(we);
	if (GameData::rd()) {
		floodlights(root, GameData::get().eff_quality());
		return;
	}
	DirectionalLight3D *sun = memnew(DirectionalLight3D);
	sun->set_rotation_degrees(Vector3(-52, 34, 0));
	sun->set_param(Light3D::PARAM_ENERGY, 0.76f);
	sun->set_color(Color(1.f, 0.985f, 0.95f));
	int q = GameData::get().eff_quality();
	sun->set_shadow(q >= 1);
	sun->set_shadow_mode(q >= 2 ? DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS : DirectionalLight3D::SHADOW_ORTHOGONAL);
	sun->set_param(Light3D::PARAM_SHADOW_MAX_DISTANCE, 95.f);
	sun->set_param(Light3D::PARAM_SHADOW_OPACITY, 0.62f);
	sun->set_param(Light3D::PARAM_SHADOW_BLUR, 1.4f);
	sun->set_param(Light3D::PARAM_SHADOW_NORMAL_BIAS, 1.2f);
	root->add_child(sun);
	// second bank of floodlights from the opposite corner: fills shadows and gives players a bright edge
	DirectionalLight3D *fill = memnew(DirectionalLight3D);
	fill->set_rotation_degrees(Vector3(-38, 205, 0));
	fill->set_param(Light3D::PARAM_ENERGY, 0.28f);
	fill->set_color(Color(0.82f, 0.9f, 1.f));
	fill->set_shadow(false);
	root->add_child(fill);
}

// colour of the turf at a point of the pitch; shared by the ground and by the 3D blades
static const char *TURF_FUNC = R"(
uniform sampler2D macro_map : filter_linear_mipmap, repeat_enable;
uniform vec3 c1 : source_color = vec3(0.150, 0.290, 0.125);
uniform vec3 c2 : source_color = vec3(0.200, 0.360, 0.158);
uniform float hl = 52.5;
uniform float hw = 34.0;
uniform float wet = 0.0;
uniform bool painted = false; // white lines are painted on the grass instead of separate strips
float ln(float d, float e) { return 1.0 - smoothstep(0.06 - e * 0.5, 0.06 + e * 0.5 + 0.004, abs(d)); }
float seg(float d, float t, float lim, float e) { return ln(d, e) * (1.0 - smoothstep(lim + 0.06, lim + 0.07 + e, abs(t))); }
float pitch_lines(vec2 p, float e) {
	vec2 a = abs(p);
	float r = length(p);
	float w = max(seg(a.x - hl, p.y, hw, e), seg(a.y - hw, p.x, hl, e));
	w = max(w, seg(p.x, p.y, hw, e));
	w = max(w, ln(r - 9.15, e));
	w = max(w, 1.0 - smoothstep(0.18, 0.20 + e, r));
	float bx = hl - a.x; // distance from the goal line
	if (bx > -0.2) {
		w = max(w, seg(bx - 16.5, p.y, 20.16, e));
		w = max(w, seg(bx - 5.5, p.y, 9.16, e));
		if (bx < 16.56) w = max(w, ln(a.y - 20.16, e));
		if (bx < 5.56) w = max(w, ln(a.y - 9.16, e));
		float s = length(vec2(bx - 11.0, p.y));
		w = max(w, 1.0 - smoothstep(0.14, 0.16 + e, s));
		if (bx > 16.5) w = max(w, ln(s - 9.15, e));
		if (bx > 0.0 && a.y < hw) w = max(w, ln(length(vec2(bx, a.y - hw)) - 1.0, e));
	}
	return w;
}
// s: 0/1 mowing stripe, w: wear, line: white paint
vec3 turf_base(vec2 p, float e, out float s, out float w, out float n, out float line) {
	float sw = (hl * 2.0) / 20.0;
	float sx = abs(fract((p.x + hl) / (sw * 2.0)) - 0.5) * 2.0 * sw;
	s = smoothstep(sw * 0.5 - e, sw * 0.5 + e, sx);
	float sz = abs(fract((p.y + hw) / 13.6) - 0.5) * 13.6;
	float s2 = smoothstep(3.4 - e, 3.4 + e, sz);
	// mip level by hand: this also runs in a vertex shader
	float px = max(e - 0.05 * float(!painted), 0.0005) * float(textureSize(macro_map, 0).x);
	vec3 m1 = textureLod(macro_map, p / 61.0, max(0.0, log2(px / 61.0))).rgb;
	vec3 m2 = textureLod(macro_map, p.yx / 13.0 + 0.37, max(0.0, log2(px / 13.0))).rgb;
	n = m1.r * 0.6 + m2.r * 0.4;
	vec3 col = mix(c1, c2, s * 0.8 + s2 * 0.2);
	col *= 0.78 + 0.44 * n;
	col = mix(col, col * vec3(1.20, 1.06, 0.72), m1.b * 0.30);
	w = smoothstep(7.0, 0.0, length(vec2(abs(p.x) - (hl - 4.0), p.y * 0.8)));
	w += smoothstep(4.0, 0.0, length(p)) * 0.5;
	line = painted ? pitch_lines(p, e) * (0.80 + 0.2 * m2.g) : 0.0;
	return col;
}
vec3 turf_finish(vec3 col, vec2 p, float w, float n, float line) {
	col = mix(col, vec3(0.30, 0.32, 0.13), w * 0.35 * n);
	float edge = smoothstep(hl + 9.0, hl + 3.0, abs(p.x)) * smoothstep(hw + 9.0, hw + 3.0, abs(p.y));
	col *= mix(0.55, 1.0, edge);
	// pools of light: slightly brighter in the middle of the pitch
	col *= 1.08 - 0.20 * smoothstep(20.0, 62.0, length(p * vec2(0.8, 1.2)));
	col *= 1.0 - 0.22 * wet;
	return mix(col, vec3(0.80, 0.83, 0.78), line);
}
)";

static const char *GRASS_HEAD = R"(
shader_type spatial;
render_mode diffuse_lambert, specular_schlick_ggx;
uniform sampler2D turf : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D turf_n : filter_linear_mipmap_anisotropic, repeat_enable;
varying vec3 wp;
)";
static const char *GRASS_BODY = R"(
void vertex() { wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; }
void fragment() {
	float dist = length(VERTEX);
	float e = fwidth(wp.x) + 0.05;
	float s, wear, n, line;
	vec3 col = turf_base(wp.xz, painted ? length(fwidth(wp.xz)) * 0.8 : e, s, wear, n, line);
	float mg = texture(macro_map, wp.zx / 13.0 + 0.37).g;
	// real blades of grass: two rotated layers hide the tiling
	vec2 u1 = wp.xz * 0.5, u2 = mat2(vec2(0.829, 0.559), vec2(-0.559, 0.829)) * wp.xz * 0.31;
	float mixk = smoothstep(0.35, 0.65, mg);
	vec3 t1 = mix(texture(turf, u1).rgb, texture(turf, u2).rgb, mixk);
	t1 = pow(t1, vec3(2.2)); // sRGB to linear by hand: identical on every GPU
	vec3 blades = t1 / vec3(0.2847, 0.4438, 0.1247);
	blades = painted ? pow(blades, vec3(1.25)) * 0.92 + 0.06 : blades * 0.75 + 0.25; // the desktop light is flatter, so the blades need more depth
	vec3 tn = mix(texture(turf_n, u1).xyz, texture(turf_n, u2).xyz, mixk) * 2.0 - 1.0;
	float near_k = 1.0 - smoothstep(25.0, 60.0, dist);
	// the mower bends the blades: neighbouring stripes catch the light differently
	vec3 wn = normalize(vec3(tn.x * 0.55 * near_k + (s - 0.5) * 0.16, 1.0, tn.y * 0.55 * near_k));
	NORMAL = normalize((VIEW_MATRIX * vec4(wn, 0.0)).xyz);
	col = turf_finish(col, wp.xz, wear, n, 0.0) * blades;
	ALBEDO = mix(col, vec3(0.78, 0.81, 0.76) * (0.55 + 0.45 * clamp(blades.g, 0.0, 1.4)), line);
	ROUGHNESS = mix(0.80 - 0.12 * s, painted ? 0.46 : 0.62, wet);
	SPECULAR = mix(0.28, painted ? 0.45 : 0.32, wet);
}
)";

static Ref<ShaderMaterial> turf_material(const String &code) {
	Ref<Shader> sh;
	sh.instantiate();
	sh->set_code(code);
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(sh);
	m->set_shader_parameter("macro_map", tex("grass_macro"));
	m->set_shader_parameter("hl", HL);
	m->set_shader_parameter("hw", HW);
	m->set_shader_parameter("wet", g_rain ? 1.f : 0.f);
	m->set_shader_parameter("painted", GameData::rd());
	if (GameData::rd()) { // a little warmer under the four lamps
		m->set_shader_parameter("c1", Color(0.172f, 0.290f, 0.112f));
		m->set_shader_parameter("c2", Color(0.232f, 0.366f, 0.146f));
	}
	return m;
}

static void grass(Node3D *root) {
	Ref<ShaderMaterial> m = turf_material(String(GRASS_HEAD) + TURF_FUNC + GRASS_BODY);
	m->set_shader_parameter("turf", tex("grass_color"));
	m->set_shader_parameter("turf_n", tex("grass_normal"));
	Ref<PlaneMesh> pm;
	pm.instantiate();
	pm->set_size(Vector2(160, 120));
	pm->set_subdivide_width(8);
	pm->set_subdivide_depth(6);
	mesh(root, pm, m, Vector3(0, -0.01f, 0));
}

// ---- 3D blades: a square of tufts that wraps endlessly around the point the camera looks at
static const char *BLADE_HEAD = R"(
shader_type spatial;
render_mode cull_disabled, diffuse_lambert, specular_schlick_ggx, skip_vertex_transform;
uniform vec3 center;
uniform float half_size = 10.0;
varying vec3 tint;
varying vec3 vn;
)";
static const char *BLADE_BODY = R"(
void vertex() {
	vec3 o = MODEL_MATRIX[3].xyz;
	vec2 sz = vec2(half_size * 2.0);
	vec2 p = o.xz + round((center.xz - o.xz) / sz) * sz;
	float d = distance(p, CAMERA_POSITION_WORLD.xz);
	float edge = max(abs(p.x - center.x), abs(p.y - center.z)) / half_size;
	float k = (1.0 - smoothstep(0.72, 1.0, edge)) * (1.0 - smoothstep(13.0, 19.0, d));
	float s, w, n, line;
	vec3 col = turf_finish(turf_base(p, 0.05, s, w, n, line), p, w, n, line);
	float h = VERTEX.y;
	vec3 lp = mat3(MODEL_MATRIX) * vec3(VERTEX.x, 0.0, VERTEX.z);
	float tall = INSTANCE_CUSTOM.x * k * (1.0 - 0.5 * clamp(w, 0.0, 1.0));
	vec3 v = vec3(p.x, 0.0, p.y) + lp * (0.6 + 0.4 * k);
	v.y = h * tall - 0.012;
	// bent by the mower along the stripe, a little by the wind
	v.x += (s * 2.0 - 1.0) * h * h * tall * 7.0;
	v.z += sin(TIME * 1.7 + p.x * 0.6 + p.y * 0.9) * h * h * tall * 1.6;
	VERTEX = (VIEW_MATRIX * vec4(v, 1.0)).xyz;
	if (k < 0.01) VERTEX = vec3(0.0, 0.0, 1e6);
	vn = (VIEW_MATRIX * vec4(lp.x * 4.0, 1.0, lp.z * 4.0, 0.0)).xyz;
	NORMAL = normalize(vn);
	tint = col * mix(0.40, 1.15, smoothstep(0.0, 0.030, h)) * (0.72 + 0.56 * INSTANCE_CUSTOM.y);
}
void fragment() {
	NORMAL = normalize(vn); // both sides of a blade are lit from above
	ALBEDO = tint;
	ROUGHNESS = mix(0.72, 0.4, wet);
	SPECULAR = mix(0.25, 0.5, wet);
	BACKLIGHT = tint * 0.35;
}
)";


static void blades(Node3D *root, int q) {
	const float half = q >= 3 ? 11.f : 9.f;
	const int side = q >= 3 ? 250 : 180;
	// one tuft: five bent triangles-with-a-waist
	PackedVector3Array vv, nn;
	PackedInt32Array ix;
	Rng r(77);
	for (int b = 0; b < 5; b++) {
		float a = (float)r.range(0, Math_TAU), ox = (float)r.range(-0.042, 0.042), oz = (float)r.range(-0.042, 0.042);
		float hh = (float)r.range(0.022, 0.038), w = (float)r.range(0.0040, 0.0062), ln = (float)r.range(-0.014, 0.014);
		Vector3 sd(std::cos(a) * w, 0, std::sin(a) * w), o(ox, 0, oz), l(-std::sin(a) * ln, 0, std::cos(a) * ln);
		int i0 = (int)vv.size();
		vv.push_back(o - sd);
		vv.push_back(o + sd);
		vv.push_back(o - sd * 0.8f + l * 0.35f + Vector3(0, hh * 0.55f, 0));
		vv.push_back(o + sd * 0.8f + l * 0.35f + Vector3(0, hh * 0.55f, 0));
		vv.push_back(o + l + Vector3(0, hh, 0));
		for (int i = 0; i < 5; i++) nn.push_back(Vector3(0, 1, 0));
		for (int i : { 0, 1, 2, 2, 1, 3, 2, 3, 4 }) ix.push_back(i0 + i);
	}
	Array arr;
	arr.resize(Mesh::ARRAY_MAX);
	arr[Mesh::ARRAY_VERTEX] = vv;
	arr[Mesh::ARRAY_NORMAL] = nn;
	arr[Mesh::ARRAY_INDEX] = ix;
	Ref<ArrayMesh> am;
	am.instantiate();
	am->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arr);
	Ref<MultiMesh> mm;
	mm.instantiate();
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_use_custom_data(true);
	mm->set_mesh(am);
	mm->set_instance_count(side * side);
	PackedFloat32Array buf;
	buf.resize((int64_t)side * side * 16);
	float *p = buf.ptrw();
	float st = half * 2.f / side;
	for (int i = 0; i < side * side; i++, p += 16) {
		float a = (float)r.range(0, Math_TAU), c = std::cos(a), sn = std::sin(a);
		float x = -half + (i % side + (float)r.randf()) * st, z = -half + (i / side + (float)r.randf()) * st;
		const float t[16] = { c, 0, sn, x, 0, 1, 0, 0, -sn, 0, c, z, (float)r.range(0.75, 1.3), (float)r.randf(), 0, 0 };
		for (int k = 0; k < 16; k++) p[k] = t[k];
	}
	mm->set_buffer(buf);
	Ref<ShaderMaterial> mt = turf_material(String(BLADE_HEAD) + TURF_FUNC + BLADE_BODY);
	mt->set_shader_parameter("half_size", half);
	MultiMeshInstance3D *mi = memnew(MultiMeshInstance3D);
	mi->set_name("Blades");
	mi->set_multimesh(mm);
	mi->set_material_override(mt);
	mi->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	mi->set_custom_aabb(AABB(Vector3(-90, -1, -90), Vector3(180, 3, 180)));
	mi->set_visible(false);
	root->add_child(mi);
}

// ---- rain: streaks that wrap around the camera; the whole fall happens in the vertex shader
static const char *RAIN_SHADER = R"(
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled, blend_add, skip_vertex_transform;
uniform vec3 eye;
varying float a;
void vertex() {
	vec3 o = MODEL_MATRIX[3].xyz;
	vec3 box = vec3(26.0, 16.0, 26.0);
	o.y -= TIME * (13.0 + 5.0 * INSTANCE_CUSTOM.x);
	o.x += TIME * 1.4;
	vec3 p = eye + mod(o - eye, box) - box * 0.5;
	vec3 to = normalize(eye - p);
	vec3 fall = normalize(vec3(-1.4, 15.0, 0.0));
	vec3 sd = normalize(cross(fall, to));
	float d = distance(eye, p);
	p += fall * VERTEX.y * 0.55 + sd * VERTEX.x * (0.006 + d * 0.0009);
	a = (0.10 + 0.10 * INSTANCE_CUSTOM.y) * smoothstep(1.0, 3.0, d) * (1.0 - smoothstep(9.0, 13.0, d)) * step(0.02, p.y);
	VERTEX = (VIEW_MATRIX * vec4(p, 1.0)).xyz;
}
void fragment() {
	ALBEDO = vec3(0.75, 0.85, 1.0);
	ALPHA = a * (1.0 - abs(UV.y - 0.5) * 2.0);
}
)";

static void rain(Node3D *root, int q) {
	Ref<QuadMesh> qm;
	qm.instantiate();
	qm->set_size(Vector2(1, 1));
	Ref<MultiMesh> mm;
	mm.instantiate();
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_use_custom_data(true);
	mm->set_mesh(qm);
	int n = GameData::rd() ? 5200 : (q >= 2 ? 1800 : 900);
	mm->set_instance_count(n);
	Rng r(5);
	for (int i = 0; i < n; i++) {
		mm->set_instance_transform(i, Transform3D(Basis(), Vector3((float)r.range(0, 26), (float)r.range(0, 16), (float)r.range(0, 26))));
		mm->set_instance_custom_data(i, Color((float)r.randf(), (float)r.randf(), 0));
	}
	Ref<Shader> sh;
	sh.instantiate();
	sh->set_code(RAIN_SHADER);
	Ref<ShaderMaterial> mt;
	mt.instantiate();
	mt->set_shader(sh);
	MultiMeshInstance3D *mi = memnew(MultiMeshInstance3D);
	mi->set_name("Rain");
	mi->set_multimesh(mm);
	mi->set_material_override(mt);
	mi->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	mi->set_custom_aabb(AABB(Vector3(-200, -50, -200), Vector3(400, 200, 400)));
	root->add_child(mi);
}

void follow(Node3D *root) {
	if (!root || !root->is_inside_tree() || !root->is_visible_in_tree()) return;
	Camera3D *cam = root->get_viewport()->get_camera_3d();
	if (!cam) return;
	Vector3 e = cam->get_global_position();
	GeometryInstance3D *dr = Object::cast_to<GeometryInstance3D>(root->get_node_or_null("Rain"));
	if (dr) Object::cast_to<ShaderMaterial>(dr->get_material_override().ptr())->set_shader_parameter("eye", e);
	GeometryInstance3D *bl = Object::cast_to<GeometryInstance3D>(root->get_node_or_null("Blades"));
	if (bl) {
		bool on = e.y < 6.5f && cam->get_fov() < 75.f;
		bl->set_visible(on);
		if (on) {
			Vector3 f = -cam->get_global_transform().basis.get_column(2);
			f.y = 0;
			f = f.length() > 0.01f ? f.normalized() : Vector3(1, 0, 0);
			Object::cast_to<ShaderMaterial>(bl->get_material_override().ptr())->set_shader_parameter("center", e + f * 9.f);
		}
	}
}

static void lines(Node3D *root) {
	if (GameData::rd()) return; // painted by the grass shader
	Ref<StandardMaterial3D> m = mat(Color(0.86f, 0.9f, 0.86f), true);
	float t = 0.12f, y = 0.012f;
	for (float s : { -1.f, 1.f }) {
		box(root, Vector3(HL * 2 + t, 0.01f, t), Vector3(0, y, HW * s), m);
		box(root, Vector3(t, 0.01f, HW * 2 + t), Vector3(HL * s, y, 0), m);
		box(root, Vector3(t, 0.01f, 40.32f), Vector3(HL * s - 16.5f * s, y, 0), m);
		for (float zs : { -1.f, 1.f }) {
			box(root, Vector3(16.5f, 0.01f, t), Vector3(HL * s - 8.25f * s, y, 20.16f * zs), m);
			box(root, Vector3(5.5f, 0.01f, t), Vector3(HL * s - 2.75f * s, y, 9.16f * zs), m);
		}
		box(root, Vector3(t, 0.01f, 18.32f), Vector3(HL * s - 5.5f * s, y, 0), m);
		mesh(root, cyl(0.16f, 0.01f), m, Vector3(HL * s - 11.f * s, y, 0));
		for (int k = 0; k < 9; k++) {
			float ang = Math::deg_to_rad(-36.f + k * 9.f);
			float cx = HL * s - 11.f * s - std::cos(ang) * 9.15f * s;
			float cz = std::sin(ang) * 9.15f;
			if (std::fabs(cx) < HL - 16.5f) box(root, Vector3(t, 0.01f, 1.45f), Vector3(cx, y, cz), m, Vector3(0, ang * s, 0));
		}
	}
	box(root, Vector3(t, 0.01f, HW * 2), Vector3(0, y, 0), m);
	Ref<TorusMesh> tor;
	tor.instantiate();
	tor->set_inner_radius(9.15f - t * 0.5f);
	tor->set_outer_radius(9.15f + t * 0.5f);
	tor->set_rings(64);
	tor->set_ring_segments(3);
	MeshInstance3D *ci = mesh(root, tor, m, Vector3(0, y, 0));
	ci->set_scale(Vector3(1, 0.02f, 1));
	mesh(root, cyl(0.2f, 0.01f), m, Vector3(0, y, 0));
}

static Ref<StandardMaterial3D> net_material() {
	Ref<Image> img = Image::create(32, 32, false, Image::FORMAT_RGBA8);
	img->fill(Color(1, 1, 1, 0));
	for (int i = 0; i < 32; i++)
		for (int j = 0; j < 2; j++) {
			img->set_pixel(i, j, Color(1, 1, 1, 0.9f));
			img->set_pixel(j, i, Color(1, 1, 1, 0.9f));
		}
	Ref<StandardMaterial3D> m;
	m.instantiate();
	m->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, ImageTexture::create_from_image(img));
	m->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA_SCISSOR);
	m->set_alpha_scissor_threshold(0.3f);
	m->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
	m->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	m->set_uv1_scale(Vector3(14, 6, 1));
	return m;
}

static MeshInstance3D *quad(Node3D *root, Vector2 size, Vector3 pos, Vector3 rot_deg, const Ref<Material> &m) {
	Ref<QuadMesh> q;
	q.instantiate();
	q->set_size(size);
	MeshInstance3D *mi = mesh(root, q, m, pos);
	mi->set_rotation_degrees(rot_deg);
	return mi;
}

static void goal(Node3D *root, float s, const Ref<StandardMaterial3D> &net) {
	Ref<StandardMaterial3D> white = mat(Color(1, 1, 1), false, 0.15f);
	float r = 0.07f;
	for (float zs : { -1.f, 1.f }) {
		mesh(root, cyl(r, GH), white, Vector3(HL * s, GH * 0.5f, GW * zs))->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_ON);
		box(root, Vector3(0.05f, GH, 0.05f), Vector3((HL + 2.f) * s, GH * 0.5f, GW * zs), white);
	}
	mesh(root, cyl(r, GW * 2 + r * 2), white, Vector3(HL * s, GH, 0), Vector3(Math_PI * 0.5f, 0, 0))->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_ON);
	quad(root, Vector2(GW * 2, GH), Vector3((HL + 2.f) * s, GH * 0.5f, 0), Vector3(0, 90, 0), net);
	quad(root, Vector2(2.f, GW * 2), Vector3((HL + 1.f) * s, GH, 0), Vector3(-90, 0, 0), net);
	for (float zs : { -1.f, 1.f }) quad(root, Vector2(2.f, GH), Vector3((HL + 1.f) * s, GH * 0.5f, GW * zs), Vector3(), net);
}

static Ref<ShaderMaterial> led(Color c);

static void boards(Node3D *root, const std::vector<String> &words) {
	Color colors[6] = { Color::html("15803d"), Color::html("e8edf2"), Color::html("b91c1c"), Color::html("15803d"), Color::html("e8edf2"), Color::html("0f3d24") };
	float seg = 10.f;
	int i = 0;
	for (float zs : { -1.f, 1.f }) {
		for (float x = -60.f; x < 60.f; x += seg) {
			float bz = (HW + 4.f) * zs;
			box(root, Vector3(seg - 0.2f, 0.95f, 0.15f), Vector3(x + seg * 0.5f, 0.48f, bz), led(colors[i % 6]));
			Label3D *l = memnew(Label3D);
			l->set_text(words.empty() ? String("PITCH MASTERS") : words[i % words.size()]);
			l->set_font_size(96);
			l->set_pixel_size(0.0085f);
			l->set_outline_size(0);
			l->set_modulate(i % 3 == 1 ? Color::html("0f5132") : Color(1, 1, 1));
			l->set_position(Vector3(x + seg * 0.5f, 0.48f, bz - 0.09f * zs));
			l->set_rotation_degrees(Vector3(0, zs < 0 ? 0 : 180, 0));
			l->set_draw_flag(Label3D::FLAG_DOUBLE_SIDED, false);
			root->add_child(l);
			i++;
		}
	}
	for (float xs : { -1.f, 1.f })
		for (float zs : { -1.f, 1.f }) {
			box(root, Vector3(0.15f, 0.95f, 26.f), Vector3((HL + 5.f) * xs, 0.48f, 18.f * zs), led(colors[(i + 1) % 6]));
			i++;
		}
}

static std::vector<Ref<ShaderMaterial>> g_crowd;
static Ref<Shader> g_crowd_shader, g_led_shader;
static float g_excite = 0.f;

static const char *CROWD_SHADER = R"(
shader_type spatial;
render_mode unshaded, cull_disabled;
uniform sampler2D people : filter_linear_mipmap, repeat_disable;
uniform vec3 home : source_color = vec3(0.7, 0.05, 0.08);
uniform vec3 away : source_color = vec3(0.1, 0.2, 0.7);
uniform float excite = 0.0;
uniform float rows = 20.0;
uniform bool seats_only = false; // the spectators are separate 3D figures
uniform float gain = 1.55;
varying vec3 wp;
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
void vertex() { wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; }
// one spectator of seat row r; returns colour + coverage
vec4 person(vec2 uv, float r, vec2 dx, vec2 dy) {
	float x = uv.x + 0.5 * mod(r, 2.0);
	vec2 id = vec2(floor(x), r);
	float h = hash(id), h2 = hash(id + 17.3), h3 = hash(id + 41.9);
	if (h > 0.95 || r < 0.0 || r >= rows) return vec4(0.0);
	float bob = max(0.0, sin(TIME * (1.8 + excite * 7.0 + h2) + h * 40.0)) * (0.02 + 0.22 * excite);
	vec2 p = vec2(fract(x), (uv.y - r - bob) / 1.75);
	if (p.y < 0.0 || p.y > 1.0) return vec4(0.0);
	float pose = floor(h3 * 4.0);
	if (hash(id + 3.3) < excite * 0.85) pose = 1.0;
	float k = pose + 4.0 * floor(h2 * 15.99);
	vec2 a = (vec2(mod(k, 16.0), floor(k / 16.0)) + vec2(0.02 + p.x * 0.96, 0.99 - p.y * 0.98)) / vec2(16.0, 4.0);
	vec4 t = textureGrad(people, a, dx / vec2(16.0, 7.0), dy / vec2(16.0, 7.0));
	float side = smoothstep(34.0, 46.0, wp.x);
	vec3 club = mix(home, away, step(hash(id + 9.1), mix(0.06, 0.92, side)));
	vec3 shirt = h2 < 0.62 ? club : (h2 < 0.78 ? vec3(0.62) : (h2 < 0.9 ? vec3(0.05, 0.06, 0.09) : vec3(0.20, 0.22, 0.28)));
	vec3 skin = mix(vec3(0.62, 0.40, 0.27), vec3(0.25, 0.13, 0.08), h3 * h3);
	vec3 c = shirt * t.r + skin * t.g + vec3(0.03, 0.025, 0.03) * t.b;
	return vec4(c * (0.75 + 0.5 * h3) / max(t.a, 0.05) * t.a, t.a);
}
void fragment() {
	vec2 uv = UV; // seats along x, rows along y
	vec2 dx = dFdx(uv), dy = dFdy(uv);
	float r = floor(uv.y);
	float fy = uv.y - r;
	// seats and concrete steps behind the people
	vec3 c = mix(vec3(0.028, 0.036, 0.062), vec3(0.055, 0.07, 0.115), smoothstep(0.1, 0.5, fy));
	float ais = abs(fract(uv.x / 34.0) - 0.5) * 34.0;
	float aisle = 1.0 - smoothstep(0.9, 1.1, ais);
	if (!seats_only) {
		vec4 b = person(uv, r, dx, dy);
		c = mix(c, b.rgb, b.a);
		vec4 f = person(uv, r - 1.0, dx, dy);
		c = mix(c, f.rgb, f.a);
	}
	c = mix(c, vec3(0.13, 0.14, 0.17) * (0.7 + 0.3 * step(0.5, fract(uv.y * 2.0))), aisle);
	// floodlight falls on the lower rows, the back rows stay in the shade of the roof
	float lit = mix(1.0, 0.42, smoothstep(0.0, 1.0, uv.y / rows)) * (wp.y > 12.5 ? 0.66 : 1.0);
	c *= lit * gain;
	// camera flashes
	vec2 id = floor(vec2(uv.x, uv.y));
	float t = floor(TIME * 5.0);
	float fl = step(0.9994 - 0.0022 * excite, hash(id + t * 1.7));
	c += fl * vec3(1.0) * (1.0 - smoothstep(0.1, 0.45, length(fract(uv) - 0.5)));
	ALBEDO = c;
}
)";

static Ref<ShaderMaterial> crowd_material(float rows, Color home, Color away) {
	if (g_crowd_shader.is_null()) {
		g_crowd_shader.instantiate();
		g_crowd_shader->set_code(CROWD_SHADER);
	}
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(g_crowd_shader);
	Ref<Texture2D> tx = ResourceLoader::get_singleton()->load("res://assets/stadium/crowd.png");
	m->set_shader_parameter("people", tx);
	m->set_shader_parameter("home", home);
	m->set_shader_parameter("away", away);
	m->set_shader_parameter("rows", rows);
	m->set_shader_parameter("excite", g_excite);
	m->set_shader_parameter("seats_only", GameData::get().gfx_fx());
	m->set_shader_parameter("gain", GameData::rd() ? 0.62f : 1.55f);
	g_crowd.push_back(m);
	return m;
}

// The bowl: every stand, wall and roof is a strip swept around a rounded rectangle that surrounds the pitch.
struct Rim {
	std::vector<Vector2> p, n;
	Rim() {
		const float ax = HL + 8.f, az = HW + 7.5f, r = 11.f;
		const int seg = 9;
		const Vector2 c[4] = { Vector2(ax - r, az - r), Vector2(-ax + r, az - r), Vector2(-ax + r, -az + r), Vector2(ax - r, -az + r) };
		for (int q = 0; q < 4; q++)
			for (int i = 0; i <= seg; i++) {
				float a = (q + (float)i / seg) * (float)Math_PI * 0.5f;
				Vector2 d(std::cos(a), std::sin(a));
				p.push_back(c[q] + d * r);
				n.push_back(d);
			}
		p.push_back(p[0]);
		n.push_back(n[0]);
	}
};

// profile: (distance from the rim, height) points; v runs along the profile, u along the rim (metres)
static void sweep(Node3D *root, const Ref<Material> &m, const std::vector<Vector2> &prof, float us = 1.f, float vs = 1.f) {
	Rim rim;
	PackedVector3Array vv, nn;
	PackedVector2Array uv;
	PackedInt32Array ix;
	int np = (int)prof.size();
	float u = 0.f;
	for (size_t i = 0; i < rim.p.size(); i++) {
		if (i) u += (rim.p[i] + rim.n[i] * prof[0].x).distance_to(rim.p[i - 1] + rim.n[i - 1] * prof[0].x);
		float v = 0.f;
		for (int k = 0; k < np; k++) {
			if (k) v += prof[k].distance_to(prof[k - 1]);
			Vector2 q = rim.p[i] + rim.n[i] * prof[k].x;
			vv.push_back(Vector3(q.x, prof[k].y, q.y));
			Vector2 t = (k + 1 < np) ? prof[k + 1] - prof[k] : prof[k] - prof[k - 1];
			t = t.normalized();
			nn.push_back(Vector3(-rim.n[i].x * t.y, t.x, -rim.n[i].y * t.y));
			uv.push_back(Vector2(u * us, v * vs));
			if (i && k) {
				int a = (int)(i - 1) * np + k - 1, b = (int)i * np + k - 1;
				for (int j : { a, a + 1, b, b, a + 1, b + 1 }) ix.push_back(j);
			}
		}
	}
	Array arr;
	arr.resize(Mesh::ARRAY_MAX);
	arr[Mesh::ARRAY_VERTEX] = vv;
	arr[Mesh::ARRAY_NORMAL] = nn;
	arr[Mesh::ARRAY_TEX_UV] = uv;
	arr[Mesh::ARRAY_INDEX] = ix;
	Ref<ArrayMesh> am;
	am.instantiate();
	am->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arr);
	mesh(root, am, m, Vector3());
}

static MeshInstance3D *halo(Node3D *root, Vector3 pos, float size);

// ---- 3D spectators: one upright figure per seat, so the stands have depth from every camera
static Ref<Shader> g_fan_shader;
static const char *FAN_SHADER = R"(
shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled, alpha_to_coverage;
uniform sampler2D people : filter_linear_mipmap_anisotropic, repeat_disable;
uniform vec3 home : source_color = vec3(0.7, 0.05, 0.08);
uniform vec3 away : source_color = vec3(0.1, 0.2, 0.7);
uniform float excite = 0.0;
varying flat vec3 shirt;
varying flat vec3 skin;
varying flat vec2 cell;
varying flat float lum;
void vertex() {
	float h = INSTANCE_CUSTOM.x, h2 = INSTANCE_CUSTOM.y, h3 = INSTANCE_CUSTOM.z, lit = INSTANCE_CUSTOM.w;
	float h4 = fract(h * 17.31 + h3 * 5.7), h5 = fract(h2 * 23.7 + h * 3.1);
	float up = step(h4, excite * 0.85);
	float bob = max(0.0, sin(TIME * (1.8 + excite * 7.0 + h2) + h * 40.0));
	VERTEX.y += bob * (0.015 + 0.24 * excite * up);
	VERTEX.x += sin(TIME * (0.7 + h2) + h * 30.0) * 0.02 * UV.y;
	float pose = up > 0.5 ? 1.0 : floor(h3 * 4.0);
	float k = pose + 4.0 * floor(h2 * 15.99);
	cell = vec2(mod(k, 16.0), floor(k / 16.0));
	float side = smoothstep(34.0, 46.0, MODEL_MATRIX[3].x);
	vec3 club = mix(home, away, step(h5, mix(0.06, 0.92, side)));
	shirt = h2 < 0.62 ? club : (h2 < 0.78 ? vec3(0.62) : (h2 < 0.9 ? vec3(0.05, 0.06, 0.09) : vec3(0.20, 0.22, 0.28)));
	skin = mix(vec3(0.62, 0.40, 0.27), vec3(0.25, 0.13, 0.08), h3 * h3);
	lum = lit * (0.62 + 0.55 * h4) * 0.66;
}
void fragment() {
	vec2 a = (cell + vec2(0.02 + UV.x * 0.96, 0.01 + UV.y * 0.98)) / vec2(16.0, 4.0);
	vec4 t = texture(people, a);
	vec3 c = (shirt * t.r + skin * t.g + vec3(0.03, 0.025, 0.03) * t.b) / max(t.a, 0.05) * t.a;
	// light from above: heads and shoulders catch it, legs sink into the row in front
	ALBEDO = c * lum * mix(1.22, 0.42, smoothstep(0.15, 0.95, UV.y));
	ALPHA = t.a;
	ALPHA_SCISSOR_THRESHOLD = 0.45;
	ALPHA_ANTIALIASING_EDGE = 0.3;
	ALPHA_TEXTURE_COORDINATE = a * vec2(textureSize(people, 0));
}
)";

static void fans(Node3D *root, Vector2 from, Vector2 to, int rows, bool upper, Color home, Color away) {
	Rim rim;
	Rng r(upper ? 91 : 19);
	std::vector<float> buf;
	Vector2 d = (to - from) / (float)rows;
	for (int k = 0; k < rows; k++) {
		Vector2 pr = from + d * (k + 0.55f);
		float u = (k % 2) * 0.31f, acc = 0.f;
		float depth = (float)k / rows;
		float lit = lerpf(1.f, 0.42f, depth * depth * (3.f - 2.f * depth)) * (upper ? 0.66f : 1.f);
		for (size_t i = 1; i < rim.p.size(); i++) {
			Vector2 a = rim.p[i - 1] + rim.n[i - 1] * pr.x, b = rim.p[i] + rim.n[i] * pr.x;
			float len = a.distance_to(b);
			Vector2 t = (b - a) / std::max(len, 0.001f);
			while (u < len) {
				float ais = std::fabs(std::fmod((acc + u) / 0.62f / 34.f, 1.f) - 0.5f) * 34.f; // same aisles as the steps
				float h = (float)r.randf(), h2 = (float)r.randf(), h3 = (float)r.randf();
				if (h < 0.95f && ais > 1.2f) {
					Vector2 p = a + t * u;
					float s = 0.94f + 0.12f * h3;
					const float row[16] = { t.x * s, 0, -t.y * s, p.x, 0, s, 0, pr.y + 0.62f, t.y * s, 0, t.x * s, p.y, h, h2, h3, lit };
					buf.insert(buf.end(), row, row + 16);
				}
				u += 0.62f;
			}
			u -= len;
			acc += len;
		}
	}
	PackedFloat32Array pb;
	pb.resize((int64_t)buf.size());
	memcpy(pb.ptrw(), buf.data(), buf.size() * sizeof(float));
	Ref<QuadMesh> q;
	q.instantiate();
	q->set_size(Vector2(0.68f, 1.30f));
	Ref<MultiMesh> mm;
	mm.instantiate();
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_use_custom_data(true);
	mm->set_mesh(q);
	mm->set_instance_count((int)(buf.size() / 16));
	mm->set_buffer(pb);
	if (g_fan_shader.is_null()) {
		g_fan_shader.instantiate();
		g_fan_shader->set_code(FAN_SHADER);
	}
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(g_fan_shader);
	Ref<Texture2D> tx = ResourceLoader::get_singleton()->load("res://assets/stadium/crowd.png");
	m->set_shader_parameter("people", tx);
	m->set_shader_parameter("home", home);
	m->set_shader_parameter("away", away);
	m->set_shader_parameter("excite", g_excite);
	g_crowd.push_back(m);
	MultiMeshInstance3D *mi = memnew(MultiMeshInstance3D);
	mi->set_multimesh(mm);
	mi->set_material_override(m);
	mi->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	root->add_child(mi);
}

static void stands(Node3D *root, Color home, Color away) {
	auto two = [](const Ref<StandardMaterial3D> &m) {
		m->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
		return m;
	};
	Ref<StandardMaterial3D> concrete = two(mat(Color::html("4a556e")));
	concrete->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, tex("concrete"));
	concrete->set_uv1_scale(Vector3(0.18f, 0.18f, 1.f));
	Ref<StandardMaterial3D> band = two(mat(Color::html("0a1020"), true));
	Ref<StandardMaterial3D> strip = two(mat(Color::html("dbeafe"), true));
	Ref<StandardMaterial3D> under = two(mat(Color::html("6b7896"), true));
	under->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, tex("roof"));
	under->set_uv1_scale(Vector3(0.12f, 0.12f, 1.f));
	Ref<StandardMaterial3D> steel = two(mat(Color::html("8492ad"), true));
	Ref<StandardMaterial3D> lamp = two(mat(Color::html("fffdf2"), true));
	const float seat = 1.f / 0.62f;
	sweep(root, concrete, { Vector2(-0.6f, 0.f), Vector2(-0.6f, 1.25f), Vector2(0.4f, 1.25f) });
	sweep(root, crowd_material(21.f, home, away), { Vector2(0.4f, 1.2f), Vector2(17.f, 11.2f) }, seat, 21.f / 19.38f);
	sweep(root, band, { Vector2(17.f, 11.2f), Vector2(17.f, 13.9f) });
	sweep(root, led(Color::html("15803d")), { Vector2(16.6f, 12.2f), Vector2(16.6f, 13.5f) });
	sweep(root, strip, { Vector2(16.9f, 11.75f), Vector2(16.9f, 11.9f) });
	sweep(root, crowd_material(20.f, home, away), { Vector2(16.9f, 13.9f), Vector2(32.f, 26.5f) }, seat, 20.f / 19.66f);
	if (GameData::get().gfx_fx()) {
		fans(root, Vector2(0.4f, 1.2f), Vector2(17.f, 11.2f), 21, false, home, away);
		fans(root, Vector2(16.9f, 13.9f), Vector2(32.f, 26.5f), 20, true, home, away);
	}
	sweep(root, concrete, { Vector2(32.f, 26.5f), Vector2(32.f, 33.f) });
	// arched roof with a light edge and a ring of floodlights
	std::vector<Vector2> arch;
	for (int i = 0; i <= 7; i++) {
		float t = i / 7.f;
		arch.push_back(Vector2(33.f - 24.f * t, 32.5f + 7.5f * std::sin(t * 2.1f)));
	}
	sweep(root, under, arch);
	Vector2 tip = arch.back();
	sweep(root, steel, { tip + Vector2(0, -0.5f), tip + Vector2(0, 0.7f) });
	sweep(root, strip, { tip + Vector2(-0.05f, -0.75f), tip + Vector2(-0.05f, -0.5f) });
	Rim rim;
	int q = GameData::get().eff_quality();
	Vector2 prev = rim.p[0] + rim.n[0] * tip.x;
	float acc = 0.f;
	for (size_t i = 1; i < rim.p.size(); i++) {
		Vector2 cur = rim.p[i] + rim.n[i] * tip.x;
		float len = prev.distance_to(cur);
		Vector2 dir = (cur - prev) / std::max(len, 0.001f);
		while (acc < len) {
			Vector2 c = prev + dir * acc;
			Vector3 pos(c.x, tip.y - 1.5f, c.y);
			float ry = std::atan2(-dir.y, dir.x);
			box(root, Vector3(4.6f, 1.1f, 0.25f), pos, lamp, Vector3(0, ry, 0));
			if (q >= 1) halo(root, pos - Vector3(c.x, 0, c.y).normalized() * 0.8f, 12.f);
			// roof ribs
			Vector3 in(c.x, tip.y + 0.1f, c.y), dirn(rim.n[i].x, 0, rim.n[i].y);
			box(root, Vector3(0.35f, 0.5f, 23.f), in + dirn * 12.f + Vector3(0, -1.2f, 0), steel, Vector3(0.17f, std::atan2(dirn.x, dirn.z), 0));
			acc += 11.f;
		}
		acc -= len;
		prev = cur;
	}
}

static Ref<StandardMaterial3D> g_halo;
static MeshInstance3D *halo(Node3D *root, Vector3 pos, float size) {
	if (g_halo.is_valid()) return quad(root, Vector2(size, size), pos, Vector3(), g_halo);
	Ref<StandardMaterial3D> m;
	m.instantiate();
	g_halo = m;
	m->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, tex("flare"));
	m->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	m->set_blend_mode(BaseMaterial3D::BLEND_MODE_ADD);
	m->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	m->set_billboard_mode(BaseMaterial3D::BILLBOARD_ENABLED);
	m->set_depth_draw_mode(BaseMaterial3D::DEPTH_DRAW_DISABLED);
	return quad(root, Vector2(size, size), pos, Vector3(), m);
}

static void corner_flags(Node3D *root, Color home, Color away) {
	Ref<StandardMaterial3D> pole = mat(Color(0.95f, 0.95f, 0.95f));
	for (float xs : { -1.f, 1.f })
		for (float zs : { -1.f, 1.f }) {
			Vector3 p(HL * xs, 0, HW * zs);
			mesh(root, cyl(0.025f, 1.6f, 6), pole, p + Vector3(0, 0.8f, 0));
			Ref<StandardMaterial3D> fm = mat(xs < 0 ? home : away);
			fm->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
			quad(root, Vector2(0.45f, 0.32f), p + Vector3(0.24f * -xs, 1.42f, 0), Vector3(0, 0, 0), fm);
		}
}

static void dugouts(Node3D *root, Color home, Color away) {
	Ref<StandardMaterial3D> base = mat(Color::html("1f2937"));
	Ref<StandardMaterial3D> glass = mat(Color(0.7f, 0.85f, 1.f, 0.35f));
	glass->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	for (float xs : { -1.f, 1.f }) {
		Vector3 c(9.f * xs, 0, -(HW + 2.4f));
		box(root, Vector3(7.f, 0.5f, 1.4f), c + Vector3(0, 0.25f, 0), base);
		box(root, Vector3(7.f, 0.08f, 1.6f), c + Vector3(0, 1.6f, 0.1f), glass);
		box(root, Vector3(7.f, 1.6f, 0.08f), c + Vector3(0, 0.8f, -0.7f), glass);
		Ref<StandardMaterial3D> seats = mat((xs < 0 ? home : away).darkened(0.2f));
		for (int i = 0; i < 6; i++) box(root, Vector3(0.45f, 0.9f, 0.4f), c + Vector3(-2.8f + i * 1.1f, 0.95f, -0.2f), seats);
	}
}

static void big_screen(Node3D *root) {
	Ref<StandardMaterial3D> frame = mat(Color::html("111827"));
	Ref<StandardMaterial3D> screen = mat(Color::html("0b1a33"), true);
	Vector3 c(HL + 23.5f, 21.f, -17.f);
	box(root, Vector3(0.6f, 7.5f, 16.f), c, frame);
	box(root, Vector3(0.2f, 6.6f, 15.f), c + Vector3(-0.35f, 0, 0), screen);
	Label3D *l = memnew(Label3D);
	l->set_name("BigScreen");
	l->set_text("PITCH MASTERS");
	l->set_font_size(160);
	l->set_pixel_size(0.022f);
	l->set_modulate(Color(1, 1, 1));
	l->set_outline_size(0);
	l->set_position(c + Vector3(-0.5f, 0, 0));
	l->set_rotation_degrees(Vector3(0, -90, 0));
	root->add_child(l);
}

static const char *LED_SHADER = R"(
shader_type spatial;
render_mode unshaded;
uniform vec3 base : source_color = vec3(0.1, 0.2, 0.6);
varying vec3 wp;
void vertex() { wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; }
void fragment() {
	float sweep = smoothstep(0.0, 0.08, fract(wp.x * 0.012 + wp.z * 0.012 - TIME * 0.18)) * (1.0 - smoothstep(0.08, 0.2, fract(wp.x * 0.012 + wp.z * 0.012 - TIME * 0.18)));
	float px = step(0.25, fract(wp.x * 22.0)) * step(0.25, fract(wp.y * 22.0));
	ALBEDO = base * (0.75 + 0.5 * sweep) * (0.85 + 0.15 * px);
}
)";

static Ref<ShaderMaterial> led(Color c) {
	if (g_led_shader.is_null()) {
		g_led_shader.instantiate();
		g_led_shader->set_code(LED_SHADER);
	}
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(g_led_shader);
	m->set_shader_parameter("base", c);
	return m;
}

void set_excitement(float e) {
	if (std::fabs(e - g_excite) < 0.01f) return;
	g_excite = e;
	for (auto &m : g_crowd)
		if (m.is_valid()) m->set_shader_parameter("excite", e);
}

void release() {
	g_crowd.clear();
	g_halo.unref();
	g_crowd_shader.unref();
	g_led_shader.unref();
	g_fan_shader.unref();
}

void build(Node3D *root, const std::vector<String> &board_words, Color home, Color away) {
	int q = GameData::get().eff_quality();
	environment(root);
	grass(root);
	if (GameData::get().gfx_fx()) blades(root, q);
	if (g_rain) rain(root, q);
	lines(root);
	Ref<StandardMaterial3D> net = net_material();
	goal(root, -1.f, net);
	goal(root, 1.f, net);
	g_crowd.clear();
	g_excite = 0.f;
	boards(root, board_words);
	stands(root, home, away);
	corner_flags(root, home, away);
	dugouts(root, home, away);
	big_screen(root);
}

} // namespace stadium
} // namespace pm
