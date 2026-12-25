#include "stadium.h"
#include <godot_cpp/classes/gradient_texture2d.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include "../game_data.h"
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/shader.hpp>

#include <godot_cpp/classes/array_mesh.hpp>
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
	WorldEnvironment *we = memnew(WorldEnvironment);
	we->set_environment(env);
	root->add_child(we);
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

static const char *GRASS_SHADER = R"(
shader_type spatial;
render_mode diffuse_lambert, specular_schlick_ggx;
uniform sampler2D turf : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D turf_n : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D macro_map : filter_linear_mipmap, repeat_enable;
uniform vec3 c1 : source_color = vec3(0.150, 0.290, 0.125);
uniform vec3 c2 : source_color = vec3(0.200, 0.360, 0.158);
uniform float hl = 52.5;
uniform float hw = 34.0;
varying vec3 wp;
void vertex() { wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; }
void fragment() {
	float dist = length(VERTEX);
	float sw = (hl * 2.0) / 20.0;
	float e = fwidth(wp.x) + 0.05;
	float sx = abs(fract((wp.x + hl) / (sw * 2.0)) - 0.5) * 2.0 * sw;
	float s = smoothstep(sw * 0.5 - e, sw * 0.5 + e, sx);
	float sz = abs(fract((wp.z + hw) / 13.6) - 0.5) * 13.6;
	float s2 = smoothstep(3.4 - e, 3.4 + e, sz);
	vec3 m1 = texture(macro_map, wp.xz / 61.0).rgb;
	vec3 m2 = texture(macro_map, wp.zx / 13.0 + 0.37).rgb;
	float n = m1.r * 0.6 + m2.r * 0.4;
	vec3 col = mix(c1, c2, s * 0.8 + s2 * 0.2);
	col *= 0.78 + 0.44 * n;
	col = mix(col, col * vec3(1.20, 1.06, 0.72), m1.b * 0.30);
	// real blades of grass: two rotated layers hide the tiling
	vec2 u1 = wp.xz * 0.5, u2 = mat2(vec2(0.829, 0.559), vec2(-0.559, 0.829)) * wp.xz * 0.31;
	float mixk = smoothstep(0.35, 0.65, m2.g);
	vec3 t1 = mix(texture(turf, u1).rgb, texture(turf, u2).rgb, mixk);
	t1 = pow(t1, vec3(2.2)); // sRGB to linear by hand: identical on every GPU
	col *= t1 / vec3(0.2847, 0.4438, 0.1247) * 0.75 + 0.25;
	vec3 tn = mix(texture(turf_n, u1).xyz, texture(turf_n, u2).xyz, mixk) * 2.0 - 1.0;
	float near_k = 1.0 - smoothstep(25.0, 60.0, dist);
	// the mower bends the blades: neighbouring stripes catch the light differently
	vec3 wn = normalize(vec3(tn.x * 0.55 * near_k + (s - 0.5) * 0.16, 1.0, tn.y * 0.55 * near_k));
	NORMAL = normalize((VIEW_MATRIX * vec4(wn, 0.0)).xyz);
	float wear = smoothstep(7.0, 0.0, length(vec2(abs(wp.x) - (hl - 4.0), wp.z * 0.8)));
	wear += smoothstep(4.0, 0.0, length(wp.xz)) * 0.5;
	col = mix(col, vec3(0.30, 0.32, 0.13), wear * 0.35 * n);
	float edge = smoothstep(hl + 9.0, hl + 3.0, abs(wp.x)) * smoothstep(hw + 9.0, hw + 3.0, abs(wp.z));
	col *= mix(0.55, 1.0, edge);
	// pools of light: slightly brighter in the middle of the pitch
	col *= 1.08 - 0.20 * smoothstep(20.0, 62.0, length(wp.xz * vec2(0.8, 1.2)));
	ALBEDO = col;
	ROUGHNESS = 0.80 - 0.12 * s;
	SPECULAR = 0.28;
}
)";

static void grass(Node3D *root) {
	Ref<Shader> sh;
	sh.instantiate();
	sh->set_code(GRASS_SHADER);
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(sh);
	m->set_shader_parameter("turf", tex("grass_color"));
	m->set_shader_parameter("turf_n", tex("grass_normal"));
	m->set_shader_parameter("macro_map", tex("grass_macro"));
	m->set_shader_parameter("hl", HL);
	m->set_shader_parameter("hw", HW);
	Ref<PlaneMesh> pm;
	pm.instantiate();
	pm->set_size(Vector2(160, 120));
	pm->set_subdivide_width(8);
	pm->set_subdivide_depth(6);
	mesh(root, pm, m, Vector3(0, -0.01f, 0));
}

static void lines(Node3D *root) {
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
	vec4 b = person(uv, r, dx, dy);
	c = mix(c, b.rgb, b.a);
	vec4 f = person(uv, r - 1.0, dx, dy);
	c = mix(c, f.rgb, f.a);
	c = mix(c, vec3(0.13, 0.14, 0.17) * (0.7 + 0.3 * step(0.5, fract(uv.y * 2.0))), aisle);
	// floodlight falls on the lower rows, the back rows stay in the shade of the roof
	float lit = mix(1.0, 0.42, smoothstep(0.0, 1.0, uv.y / rows)) * (wp.y > 12.5 ? 0.66 : 1.0);
	c *= lit * 1.55;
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
}

void build(Node3D *root, const std::vector<String> &board_words, Color home, Color away) {
	environment(root);
	grass(root);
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
