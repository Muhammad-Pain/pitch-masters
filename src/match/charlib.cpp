#include "charlib.h"
#include "../game_data.h"
#include "stadium.h"

#include <godot_cpp/classes/importer_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/classes/skin.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/variant/typed_array.hpp>

using namespace godot;

namespace pm {

static const char *MODEL_PATH = "res://assets/characters/player.gltf";

static const char *TEX_NAMES[6] = { "fabric", "creases", "skin", "hair", "head", "leather" };

static const char *KIT_SHADER = R"GLSL(shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;
uniform vec3 shirt : source_color = vec3(0.1, 0.3, 0.9);
uniform vec3 shirt2 : source_color = vec3(1.0);
uniform vec3 accent : source_color = vec3(0.0, 0.45, 0.2);
uniform vec3 shorts : source_color = vec3(1.0);
uniform vec3 socks : source_color = vec3(0.1, 0.3, 0.9);
uniform vec3 boots : source_color = vec3(0.08);
uniform vec3 skin : source_color = vec3(0.9, 0.75, 0.6);
uniform vec3 hair : source_color = vec3(0.1, 0.08, 0.06);
uniform vec3 gloves : source_color = vec3(0.9);
uniform vec3 iris : source_color = vec3(0.2, 0.11, 0.05);
uniform int pattern = 0;
uniform bool keeper = false;
uniform bool captain = false;
uniform bool cap = false;
uniform int hair_style = 0;
uniform bool beard = false;
uniform int number = 10;
uniform float detail = 1.0;
uniform float wet = 0.0;
uniform sampler2D tex_fabric : filter_linear_mipmap, repeat_enable;
uniform sampler2D tex_creases : filter_linear_mipmap, repeat_enable;
uniform sampler2D tex_skin : filter_linear_mipmap, repeat_enable;
uniform sampler2D tex_hair : filter_linear_mipmap, repeat_enable;
uniform sampler2D tex_head : filter_linear_mipmap, repeat_enable;
uniform sampler2D tex_leather : filter_linear_mipmap, repeat_enable;
uniform sampler2D digits : filter_linear_mipmap_anisotropic, repeat_disable;
varying flat int region;
varying vec3 bp;
varying float ao;
varying float extra;
varying vec3 bnrm; // rough bind-pose normal, only used to choose projection planes
float hash3(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float hash2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise2(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), f.x), mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), f.x), f.y);
}
void vertex() {
	region = int(UV.x * 16.0);
	bp = CUSTOM0.xyz;
	ao = UV2.x;
	extra = UV.y;
	float sx = sign(bp.x), hx = abs(bp.x);
	if (region == 6 || region == 5 || region == 9) bnrm = bp - vec3(0.0, 1.68, 0.02);
	else if (bp.y > 1.25 && hx > 0.19) bnrm = vec3(0.0, bp.y - 1.44, bp.z + 0.06);
	else if (region == 3) bnrm = vec3((bp.x - sx * 0.089) * 3.0, bp.y - 0.02, 0.02);
	else if (region == 0) bnrm = vec3(bp.x / 0.034, 0.0, (bp.z + 0.01) / 0.015);
	else bnrm = vec3(bp.x - sx * 0.095, 0.0, bp.z);
	if (region == 5) {
		float len = hair_style == 1 ? 0.0005 : (hair_style == 2 ? 0.015 : (hair_style == 4 ? 0.017 : 0.0055));
		if (hair_style == 4) len *= 0.75 + 0.5 * noise2(bp.xz * 90.0 + bp.y * 60.0);
		if (hair_style == 2) len *= 0.6 + 0.7 * smoothstep(1.72, 1.80, bp.y) + 0.25 * noise2(vec2(bp.x * 70.0, bp.z * 18.0));
		if (cap) len = min(len, 0.004);
		VERTEX += NORMAL * len * extra;
		if (hair_style == 3) VERTEX = vec3(0.0);
	}
	if (region == 9 && !cap) VERTEX = vec3(0.0);
}
// Triplanar detail map: xyz = bind-space gradient of the relief, w = blue channel (shading / mottling)
vec4 relief(sampler2D t, float k, vec3 w) {
	vec4 r = vec4(0.0);
	vec3 a = texture(t, bp.xy * k).rgb, b = texture(t, bp.zy * k).rgb;
	r += w.z * vec4(a.x - 0.5, a.y - 0.5, 0.0, a.z);
	r += w.x * vec4(0.0, b.y - 0.5, b.x - 0.5, b.z);
	if (w.y > 0.02) {
		vec3 c = texture(t, bp.xz * k).rgb;
		r += w.y * vec4(c.x - 0.5, 0.0, c.y - 0.5, c.z);
	}
	return r;
}
float aa(float edge, float v) { float w = max(fwidth(v), 0.0001); return smoothstep(edge - w, edge + w, v); }
float band(float v, float a, float b) { return aa(a, v) * (1.0 - aa(b, v)); }
float digit(int n, vec2 p) {
	if (p.x < 0.0 || p.x > 1.0 || p.y < 0.0 || p.y > 1.0) return 0.0;
	return textureLod(digits, vec2((float(n) + p.x) / 10.0, 1.0 - p.y), clamp(log2(max(length(dFdx(p)), length(dFdy(p))) * 128.0), 0.0, 4.0)).r;
}
// jersey number centred in p, digit height 1
float jersey(vec2 p) {
	const float w = 0.80;
	if (number > 9) return max(digit(number / 10, vec2((p.x + w) / w, p.y + 0.5)), digit(number % 10, vec2(p.x / w, p.y + 0.5)));
	return digit(number, vec2(p.x / w + 0.5, p.y + 0.5));
}
// woven ornament: rows of stepped rhombs with small crosses (original design)
float ornament(vec2 p) {
	vec2 c = fract(p) - 0.5;
	float d = abs(c.x) + abs(c.y);
	float r = band(d, 0.30, 0.42) + (1.0 - aa(0.14, d));
	vec2 q = fract(p + 0.5) - 0.5;
	r += (1.0 - aa(0.045, min(abs(q.x), abs(q.y)))) * (1.0 - aa(0.16, max(abs(q.x), abs(q.y))));
	return clamp(r, 0.0, 1.0);
}
float hairline(vec3 p) {
	float x = abs(p.x);
	float front = 1.762 - 2.2 * x * x - 0.030 * smoothstep(0.045, 0.075, x);
	float side = 1.700;
	return p.z > 0.055 ? front : (p.z > 0.0 ? mix(side, front, smoothstep(0.03, 0.055, p.z)) : mix(1.612, side, smoothstep(-0.045, 0.0, p.z)));
}
void fragment() {
	vec3 c = skin;
	float rough = 0.55, spec = 0.4, h = 0.0, light = 0.0;
	float ax = abs(bp.x);
	float near_f = detail * (1.0 - smoothstep(6.0, 16.0, -VERTEX.z)); // fine detail only close to the camera
	float ang = atan(bp.x, bp.z);
	vec3 pw = pow(abs(normalize(bnrm)) + 0.001, vec3(4.0));
	pw /= pw.x + pw.y + pw.z;
	vec3 grad = vec3(0.0); // detail relief in bind space
	bool hd = detail > 0.5;
	float cloth = 0.0;
	// cylindrical map of single hairs on the head
	vec3 hm = vec3(0.6);
	if (hd && region == 6) {
		vec2 hu = vec2(atan(bp.x, bp.z - 0.02) / 6.28318 + 0.5, (1.85 - bp.y) / 0.35);
		vec2 gx = vec2(length(dFdx(bp)) / 0.55, dFdx(hu.y)), gy = vec2(length(dFdy(bp)) / 0.55, dFdy(hu.y));
		hm = textureGrad(tex_head, hu, gx, gy).rgb;
	}
	if (region == 6 || region == 4 || region == 7) {
		// ---- skin
		vec4 sk = hd ? relief(tex_skin, 9.0, pw) : vec4(0.0, 0.0, 0.0, 0.5);
		grad += sk.xyz * 0.55 * near_f;
		c = skin * mix(vec3(0.90, 0.86, 0.84), vec3(1.08, 1.08, 1.08), sk.w);
		rough = 0.50 + 0.10 * sk.w;
		light = 0.10;
		if (region == 4 && keeper && bp.y > 1.2) { cloth = 1.0; grad = vec3(0.0); c = shirt; rough = 0.75; light = 0.0; }
		if (region == 7 && keeper) { c = mix(gloves, shirt, band(abs(ax - 0.80), 0.0, 0.012)); rough = 0.6; light = 0.0; }
		if (region == 6 && bp.y > 1.545) {
			float front = smoothstep(0.035, 0.075, bp.z);
			vec2 f = vec2(ax, bp.y);
			float strand = hd ? hm.r : noise2(vec2(ax * 900.0 + bp.y * 260.0, bp.y * 220.0));
			// warm cheeks, nose and ears; darker eye sockets
			c = mix(c, c * vec3(1.06, 0.84, 0.80), 0.55 * front * (1.0 - smoothstep(0.012, 0.035, length((f - vec2(0.046, 1.648)) * vec2(1.0, 1.2)))));
			c = mix(c, c * vec3(1.05, 0.86, 0.82), 0.5 * front * (1.0 - smoothstep(0.008, 0.022, length(f - vec2(0.0, 1.645)))));
			c = mix(c, c * vec3(1.04, 0.85, 0.82), 0.5 * smoothstep(0.074, 0.082, ax));
			c *= 1.0 - 0.20 * front * (1.0 - smoothstep(0.012, 0.030, length((f - vec2(0.033, 1.688)) * vec2(1.0, 1.5))));
			// lips
			float lw = 0.0265;
			float t = clamp(ax / lw, 0.0, 1.0);
			float up = 1.6205 - 0.0065 * t * t + 0.0012 * smoothstep(0.0, 0.3, t), lo = 1.6015 + 0.0115 * t * t;
			float lip = front * (1.0 - smoothstep(lw * 0.92, lw, ax)) * smoothstep(lo - 0.0015, lo + 0.0015, bp.y) * (1.0 - smoothstep(up - 0.0015, up + 0.0015, bp.y));
			c = mix(c, skin * vec3(0.80, 0.50, 0.47), lip * 0.75);
			rough = mix(rough, 0.35, lip);
			// brows
			float by = 1.7065 + 0.0035 * smoothstep(0.012, 0.042, ax) - 0.007 * smoothstep(0.044, 0.062, ax);
			float bw = mix(0.0052, 0.0022, smoothstep(0.03, 0.06, ax));
			float brow = front * (1.0 - smoothstep(bw * 0.55, bw * 1.15, abs(bp.y - by))) * smoothstep(0.011, 0.017, ax) * (1.0 - smoothstep(0.054, 0.062, ax));
			if (hd) c = mix(mix(c, hair, brow * 0.28), hair * 0.7, clamp(hm.b * 1.25, 0.0, 1.0) * front);
			else c = mix(c, hair * 0.8, brow * (0.72 + 0.28 * strand));
			// lash line
			// beard: jaw, chin and moustache; a light stubble when shaved
			float jaw = 1.598 + 0.020 * smoothstep(0.030, 0.052, ax) + 0.034 * smoothstep(0.054, 0.070, ax);
			float bd = (1.0 - smoothstep(jaw - 0.010, jaw + 0.006, bp.y)) * smoothstep(1.550, 1.568, bp.y + 0.35 * max(0.05 - bp.z, 0.0) * 0.0);
			bd *= smoothstep(0.012, 0.034, bp.z) * (1.0 - 0.45 * smoothstep(0.036, 0.060, ax));
			float mo = front * smoothstep(1.619, 1.622, bp.y) * (1.0 - smoothstep(1.630, 1.634, bp.y)) * (1.0 - smoothstep(0.028, 0.036, ax));
			float gl = front * smoothstep(0.024, 0.030, ax) * (1.0 - smoothstep(0.036, 0.046, ax)) * (1.0 - smoothstep(1.626, 1.633, bp.y));
			bd = clamp(max(max(bd, mo), gl), 0.0, 1.0) * (1.0 - lip);
			float sb = smoothstep(0.066, 0.072, ax) * smoothstep(0.010, 0.020, bp.z) * (1.0 - smoothstep(0.050, 0.062, bp.z)) * smoothstep(1.64, 1.66, bp.y) * (1.0 - smoothstep(1.71, 1.72, bp.y));
			bd = max(bd, sb);
			if (hd) {
				float bs = smoothstep(0.08, 0.75, hm.g);
				c = mix(c, c * 0.62 + hair * 0.25, bd * (beard ? 0.70 : 0.16)); // shadow of the roots
				c = mix(c, hair * (0.6 + 0.5 * hm.r), bd * bs * (beard ? 0.88 : 0.10));
			} else c = mix(c, hair * (0.75 + 0.5 * strand), bd * (beard ? 0.46 + 0.40 * strand : 0.10));
			rough = mix(rough, 0.85, beard ? bd : 0.0);
			// scalp under the hair shell
			float on_ear = step(0.075, ax) * step(-0.03, bp.z) * step(bp.z, 0.045) * step(bp.y, 1.725);
			float hl = smoothstep(-0.004, 0.005, bp.y - hairline(bp) + (strand - 0.5) * 0.008) * (1.0 - on_ear);
			float dens = hair_style == 3 ? 0.18 : (hair_style == 1 ? 0.72 : 1.0);
			c = mix(c, hair * (0.75 + 0.4 * strand), hl * dens);
			rough = mix(rough, 0.8, hl * dens);
		}
	} else if (region == 5) {
		// ---- hair shell with combed strands
		vec2 sp = hair_style == 4 ? vec2(bp.x + bp.y, bp.z - bp.y) * 260.0 : vec2(bp.x * 620.0 + noise2(bp.xz * 40.0) * 5.0, (bp.z + bp.y) * 60.0);
		float s = noise2(sp);
		if (hd) {
			vec2 hp = hair_style == 4 ? vec2(bp.x + bp.y * 0.6 + 0.012 * sin(bp.z * 260.0), bp.z - bp.y + 0.012 * sin(bp.x * 240.0)) * 6.0 : vec2(bp.x * 5.2 + 0.03 * sin(bp.z * 34.0), (bp.z - bp.y) * 3.2);
			vec3 ht = texture(tex_hair, hp).rgb;
			s = ht.r;
			grad += vec3(ht.g - 0.5, 0.0, 0.0) * 1.1;
		}
		c = hair * (0.45 + 1.15 * s);
		if (hair_style == 1) c = mix(skin * 0.75, hair, 0.75) * (0.85 + 0.3 * s);
		h += hd ? 0.0 : near_f * 0.0012 * s;
		rough = 0.62;
		spec = 0.3;
	} else if (region == 8) {
		// ---- eyes
		float r = acos(clamp(extra, -1.0, 1.0));
		c = vec3(0.86, 0.84, 0.82) * (1.0 - 0.25 * smoothstep(0.5, 1.2, r));
		float ir = 1.0 - smoothstep(0.42, 0.47, r);
		c = mix(c, iris * (0.7 + 0.9 * smoothstep(0.15, 0.4, r)) * (1.0 - 0.6 * smoothstep(0.36, 0.46, r)), ir);
		c = mix(c, vec3(0.008), 1.0 - smoothstep(0.17, 0.21, r));
		rough = 0.08;
		spec = 0.6;
	} else if (region == 9) {
		// ---- embroidered cap: black with white arches and almond motifs
		float a = atan(bp.x, bp.z - 0.025) / 6.28318;
		c = vec3(0.012);
		float w = 0.0;
		if (extra < 0.34) {
			vec2 q = vec2(fract(a * 24.0) - 0.5, extra / 0.34);
			w = band(length(vec2(q.x, q.y - 0.15) * vec2(1.0, 0.7)), 0.34, 0.42) + (1.0 - aa(0.07, length(q - vec2(0.0, 0.3)))) + band(extra, 0.0, 0.04) + band(extra, 0.30, 0.335);
		} else {
			vec2 q = vec2(fract(a * 4.0) - 0.5, (extra - 0.36) / 0.6);
			vec2 e = (q - vec2(0.06 * sin(q.y * 4.0), 0.42)) * vec2(3.4 - q.y * 0.8, 2.3);
			float l = length(e);
			w = band(l, 0.62, 0.72) + band(l, 0.34, 0.41) * 0.8 + (1.0 - aa(0.12, l));
		}
		c = mix(c, vec3(0.52), clamp(w, 0.0, 1.0) * (0.85 + 0.15 * hash2(floor(vec2(a * 900.0, extra * 90.0)))));
		h += near_f * 0.0006 * w;
		rough = 0.85;
	} else if (region == 0) {
		// ---- shirt
		c = shirt;
		vec3 t2 = shirt2;
		if (pattern == 1) c = mix(c, t2, aa(0.0, sin(bp.x * 44.0)));
		else if (pattern == 2) c = mix(c, t2, aa(0.0, sin(bp.y * 40.0)) * step(ax, 0.21));
		else if (pattern == 3) c = mix(c, t2, 1.0 - aa(0.055, abs(bp.x + (bp.y - 1.2) * 0.8)));
		else if (pattern == 4) c = mix(c, t2, aa(0.0, bp.x));
		else if (pattern == 5) {
			// ornamental kit: lace bands on the shoulders, tonal rhombs on the body (own pattern)
			float yl = bp.y - (1.405 + 0.030 * smoothstep(0.10, 0.17, ax));
			float yoke = aa(0.0, yl) * aa(0.070, ax) * (1.0 - aa(0.300, ax));
			float across = bp.z > -0.055 ? yl : 0.12 - yl * 0.5; // runs over the shoulder
			vec2 q = vec2(ax * 46.0, across * 46.0);
			float row = floor(q.y);
			float lace = mod(row, 2.0) < 0.5 ? ornament(q) : ornament(q * vec2(2.0, 1.0) + 0.5) * 0.8;
			lace = max(lace, 1.0 - aa(0.10, min(fract(q.y), 1.0 - fract(q.y))));
			lace = mix(lace, 0.45, smoothstep(0.25, 0.8, fwidth(q.x))); // fades to a flat tint far away
			c = mix(c, t2, yoke * lace * 0.92);
			float big = abs(fract(bp.x * 4.4 + 0.5) - 0.5) / 4.4 + abs(fract(bp.y * 3.1) - 0.5) / 3.1 * 0.72;
			float tone = (aa(0.0, sin(big * 190.0)) * 0.6 + ornament(bp.xy * 34.0) * 0.4) * (1.0 - yoke) * step(ax, 0.22) * step(0.0, bp.z);
			c *= 1.0 - 0.16 * tone * detail;
		} else {
			c *= 1.0 - 0.05 * aa(0.0, sin((bp.y + ax * 0.5) * 60.0));
		}
		// cuffs, hem, collar
		float cuff = aa(0.378, ax);
		c = mix(c, pattern == 5 ? mix(accent, t2, ornament(vec2(ang * 10.0, (ax - 0.378) * 46.0))) : t2, cuff);
		c = mix(c, pattern == 5 ? mix(accent, t2, step(0.5, extra)) : t2, step(0.5, extra));
		// open V-neck
		float v = (1.0 - aa(0.0, ax - (bp.y - 1.440) * 0.75)) * step(0.0, bp.z);
		float vt = (1.0 - aa(0.011, ax - (bp.y - 1.440) * 0.75)) * step(0.0, bp.z) * step(ax, 0.062);
		c = mix(c, pattern == 5 ? mix(t2, accent, band(ax - (bp.y - 1.440) * 0.75, 0.0065, 0.011)) : t2, vt);
		c = mix(c, skin * 0.9, v);
		// crest (own shield) over the heart
		vec2 cr = (bp.xy - vec2(0.078, 1.345)) / 0.026;
		float sh = max(abs(cr.x) * 0.95, max(cr.y, -cr.y * 0.75 + abs(cr.x) * 0.55));
		if (bp.z > 0.0) {
			c = mix(c, t2, 1.0 - aa(1.0, sh));
			c = mix(c, accent, (1.0 - aa(0.80, sh)));
			c = mix(c, t2, band(length(cr), 0.28, 0.45));
		}
		// numbers
		float bn = bp.z < -0.02 ? jersey((bp.xy - vec2(0.0, 1.245)) * vec2(-1.0, 1.0) / 0.215) : jersey((bp.xy - vec2(0.0, 1.235)) / 0.088);
		vec3 nc = dot(c, vec3(0.3, 0.6, 0.1)) > 0.35 && pattern != 1 && pattern != 2 ? (dot(t2, vec3(0.33)) > 0.6 ? vec3(0.03) : t2) : t2;
		if (pattern == 5) { // gold edge around the digits
			c = mix(c, vec3(0.62, 0.40, 0.12), smoothstep(0.12, 0.35, bn) * step(ax, 0.19));
			bn = smoothstep(0.62, 0.80, bn);
			nc = t2;
		}
		c = mix(c, nc, bn * step(ax, 0.19));
		// captain's armband
		if (captain && bp.x > 0.0) c = mix(c, mix(vec3(0.55, 0.012, 0.02), mix(vec3(0.90), vec3(0.0, 0.26, 0.09), aa(0.368, ax)), aa(0.330, ax)), band(ax, 0.318, 0.392));
		cloth = 1.0;
		rough = 0.78;
		spec = 0.25;
	} else if (region == 1) {
		c = shorts;
		float s = sign(bp.x);
		float side = (1.0 - aa(0.016, abs(bp.z + 0.004))) * step(0.13, ax);
		if (pattern == 5) {
			float pw = 0.030 - 0.030 * smoothstep(0.70, 0.665, bp.y); // panel that ends in a point
			float pz = abs(bp.z + 0.004);
			c = mix(c, mix(shirt, vec3(0.92), ornament(vec2(pz * 34.0, bp.y * 26.0)) * step(pz, pw * 0.8)), (1.0 - aa(pw, pz)) * step(0.13, ax) * step(0.665, bp.y));
			c = mix(c, mix(accent, shirt, aa(0.597, bp.y)), 1.0 - aa(0.608, bp.y));
		} else c = mix(c, shirt, side);
		c = mix(c, dot(shorts, vec3(0.33)) > 0.45 ? shirt : vec3(0.95), jersey((bp.xy - vec2(0.105, 0.70)) / 0.062) * step(0.0, bp.z) * (distance(shorts, shirt) > 0.2 ? 1.0 : 0.0));
		cloth = 1.0;
		rough = 0.78;
		spec = 0.25;
	} else if (region == 2) {
		c = socks;
		c = mix(c, pattern == 5 ? accent : shirt2, pattern == 5 ? band(bp.y, 0.392, 0.402) : band(bp.y, 0.405, 0.430));
		cloth = 0.35;
		h += near_f * 0.0003 * sin(atan(bp.x - sign(bp.x) * 0.089, bp.z) * 60.0);
		rough = 0.9;
		spec = 0.15;
	} else if (region == 3) {
		c = boots;
		float st = aa(0.35, sin((bp.y * 0.9 + bp.z * 0.5) * 190.0)) * step(0.03, bp.y) * step(bp.y, 0.075) * step(-0.01, bp.z) * step(bp.z, 0.06);
		vec3 bc = dot(boots, vec3(0.33)) > 0.5 ? (pattern == 5 ? accent : vec3(0.05)) : vec3(0.95);
		c = mix(c, bc, st * 0.85);
		c = mix(c, bc, 1.0 - aa(0.018, bp.y));
		// laces
		float lx = bp.x - sign(bp.x) * 0.087;
		if (pattern == 5) c = mix(c, vec3(0.03, 0.035, 0.07), max(1.0 - aa(-0.055, bp.z - 0.1 * (bp.y - 0.05)), step(0.10, bp.y)));
		c = mix(c, pattern == 5 ? vec3(0.03, 0.035, 0.07) : vec3(0.9), aa(-0.2, sin(bp.z * 420.0)) * (1.0 - aa(0.013, abs(lx))) * step(0.02, bp.z) * step(bp.z, 0.085) * step(0.065, bp.y) * 0.8);
		rough = 0.32;
		spec = 0.55;
	} else if (region == 10) { c = vec3(0.012, 0.009, 0.008); rough = 0.8; }
	else { c = vec3(0.10); rough = 0.4; }
	if (hd && cloth > 0.0) {
		vec4 cr = relief(tex_creases, 1.55, pw);
		grad += cr.xyz * 1.25 * cloth;
		c *= mix(1.0, 0.82 + 0.24 * cr.w, cloth);
		if (near_f > 0.01) {
			vec4 fb = relief(tex_fabric, 26.0, pw);
			grad += fb.xyz * 0.85 * near_f;
			c *= mix(1.0, 0.62 + 0.50 * fb.w, near_f);
		}
	}
	if (hd && region == 3) {
		vec4 le = relief(tex_leather, 14.0, pw);
		grad += le.xyz * 0.45 * near_f;
		c *= mix(1.0, 0.82 + 0.22 * le.w, near_f);
	}
	vec3 n = normalize(NORMAL);
	if (hd) {
		// bump mapping without tangents (surface gradient): works for any projection
		vec3 dx = dFdx(VERTEX), dy = dFdy(VERTEX);
		vec3 r1 = cross(dy, n), r2 = cross(n, dx);
		float det = dot(dx, r1);
		float hx = dFdx(h) - dot(grad, dFdx(bp)), hy = dFdy(h) - dot(grad, dFdy(bp));
		vec3 g = sign(det) * (hx * r1 + hy * r2);
		n = normalize(abs(det) * n - g);
	}
	NORMAL = n;
	if (!FRONT_FACING && region < 3) c *= 0.3;
	ALBEDO = c * mix(0.58, 1.0, ao);
	ROUGHNESS = rough;
	SPECULAR = spec * ao;
	BACKLIGHT = c * vec3(1.0, 0.45, 0.32) * light;
	RIM = region < 3 ? 0.06 : 0.18;
	RIM_TINT = 0.5;
#if CURRENT_RENDERER == RENDERER_FORWARD_PLUS
	// light spreads under the skin; the rim is left to the four floodlight banks
	SSS_STRENGTH = light * 2.2;
	RIM *= 0.5;
	ROUGHNESS = mix(rough, rough * 0.62, wet);
#endif
}
)GLSL";

CharLib &CharLib::get() {
	static CharLib c;
	return c;
}

void CharLib::shutdown() {
	scene.unref();
	mesh.unref();
	shader.unref();
	digits.unref();
	for (auto &t : detail_tex) t.unref();
	ok = false;
}

bool CharLib::init() {
	if (ok) return true;
	if (!ResourceLoader::get_singleton()->exists(MODEL_PATH)) return false;
	scene = ResourceLoader::get_singleton()->load(MODEL_PATH);
	if (scene.is_null()) return false;
	Node *inst = scene->instantiate();
	if (!inst) return false;
	MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(inst->find_child("Mannequin", true, false));
	Skeleton3D *sk = Object::cast_to<Skeleton3D>(inst->find_child("Skeleton3D", true, false));
	if (!mi || !sk || mi->get_mesh().is_null()) {
		inst->queue_free();
		return false;
	}
	Ref<Mesh> src = mi->get_mesh();
	bone_thigh_r = sk->find_bone("DEF-thigh.R");
	bone_shin_r = sk->find_bone("DEF-shin.R");
	bone_thigh_l = sk->find_bone("DEF-thigh.L");
	bone_shin_l = sk->find_bone("DEF-shin.L");
	bone_spine = sk->find_bone("DEF-spine.003");
	bone_upper_arm_l = sk->find_bone("DEF-upper_arm.L");
	bone_upper_arm_r = sk->find_bone("DEF-upper_arm.R");
	bone_head = sk->find_bone("DEF-head");
	if (bone_spine >= 0) spine_rest = sk->get_bone_global_rest(bone_spine);
	Ref<ImporterMesh> im;
	im.instantiate();
	for (int s = 0; s < src->get_surface_count(); s++) {
		Array arr = src->surface_get_arrays(s);
		PackedVector3Array verts = arr[Mesh::ARRAY_VERTEX];
		PackedInt32Array bones = arr[Mesh::ARRAY_BONES];
		int n = (int)verts.size();
		int per = n > 0 ? (int)bones.size() / n : 4;
		PackedFloat32Array bind; // bind-pose position: the shader paints the kit and the face from it
		bind.resize(n * 3);
		float *bw = bind.ptrw();
		const Vector3 *vr = verts.ptr();
		for (int i = 0; i < n; i++) {
			bw[i * 3] = vr[i].x;
			bw[i * 3 + 1] = vr[i].y;
			bw[i * 3 + 2] = vr[i].z;
		}
		arr[Mesh::ARRAY_CUSTOM0] = bind;
		uint64_t flags = (per == 8 ? (uint64_t)Mesh::ARRAY_FLAG_USE_8_BONE_WEIGHTS : 0) | ((uint64_t)Mesh::ARRAY_CUSTOM_RGB_FLOAT << Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT);
		im->add_surface(Mesh::PRIMITIVE_TRIANGLES, arr, TypedArray<Array>(), Dictionary(), Ref<Material>(), String("s") + I(s), flags);
	}
	uint64_t t0 = Time::get_singleton()->get_ticks_msec();
	im->generate_lods(60.f, 60.f, Array());
	mesh = im->get_mesh();
	if (OS::get_singleton()->has_feature("editor")) UtilityFunctions::print("player LODs ms ", (int64_t)(Time::get_singleton()->get_ticks_msec() - t0), " lods ", im->get_surface_lod_count(0));
	inst->queue_free();
	if (mesh.is_null()) return false;
	shader.instantiate();
	shader->set_code(String::utf8(KIT_SHADER));
	digits = ResourceLoader::get_singleton()->load("res://assets/characters/digits.png");
	for (int i = 0; i < 6; i++) detail_tex[i] = ResourceLoader::get_singleton()->load(String("res://assets/tex/") + TEX_NAMES[i] + ".png");;
	ok = true;
	return true;
}

Ref<ShaderMaterial> CharLib::material(const KitColors &k) const {
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(shader);
	m->set_shader_parameter("shirt", k.shirt);
	m->set_shader_parameter("shirt2", k.shirt2);
	m->set_shader_parameter("shorts", k.shorts);
	m->set_shader_parameter("socks", k.socks);
	m->set_shader_parameter("boots", k.boots);
	m->set_shader_parameter("skin", k.skin);
	m->set_shader_parameter("hair", k.hair);
	m->set_shader_parameter("gloves", k.gloves);
	m->set_shader_parameter("pattern", k.pattern);
	m->set_shader_parameter("keeper", k.keeper);
	m->set_shader_parameter("hair_style", k.hair_style);
	m->set_shader_parameter("beard", k.beard);
	m->set_shader_parameter("accent", k.accent);
	m->set_shader_parameter("iris", k.iris);
	m->set_shader_parameter("captain", k.captain);
	m->set_shader_parameter("cap", k.cap);
	m->set_shader_parameter("number", clampi(k.number, 0, 99));
	m->set_shader_parameter("digits", digits);
	for (int i = 0; i < 6; i++) m->set_shader_parameter(String("tex_") + TEX_NAMES[i], detail_tex[i]);
	m->set_shader_parameter("wet", stadium::is_raining() ? 1.0f : 0.0f);
	m->set_shader_parameter("detail", GameData::get().eff_quality() >= 1 ? 1.0f : 0.0f);
	return m;
}

KitColors CharLib::team_kit(Color shirt, Color shorts, int seed) {
	KitColors k;
	k.shirt = shirt;
	k.shorts = shorts;
	float lum = shirt.get_luminance();
	k.shirt2 = shorts.is_equal_approx(shirt) ? (lum > 0.5f ? Color(0.08f, 0.1f, 0.18f) : Color(1, 1, 1)) : shorts;
	if (std::fabs(k.shirt2.get_luminance() - lum) < 0.12f) k.shirt2 = lum > 0.5f ? Color(0.08f, 0.1f, 0.18f) : Color(1, 1, 1);
	k.socks = shirt;
	Rng r((uint64_t)(seed * 977 + 13));
	k.pattern = r.irange(0, 9) < 5 ? 0 : r.irange(1, 4);
	static const Color boots[4] = { Color(0.07f, 0.07f, 0.09f), Color(0.95f, 0.95f, 0.95f), Color(0.9f, 0.2f, 0.1f), Color(0.1f, 0.55f, 0.95f) };
	k.boots = boots[r.irange(0, 3)];
	return k;
}

void CharLib::ornament_kit(KitColors &k) {
	k.pattern = 5;
	k.shirt2 = k.shirt.get_luminance() > 0.72f ? Color(0.75f, 0.05f, 0.1f) : Color(0.88f, 0.88f, 0.88f);
	k.accent = Color(0.0f, 0.36f, 0.15f);
	if (k.shirt.g > k.shirt.r && k.shirt.g > k.shirt.b) k.accent = Color(0.72f, 0.05f, 0.1f);
	k.boots = Color(0.80f, 0.80f, 0.78f);
}

Color CharLib::skin_tone(int i) {
	static const Color t[6] = { Color(0.86f, 0.68f, 0.56f), Color(0.8f, 0.6f, 0.45f), Color(0.72f, 0.52f, 0.37f), Color(0.6f, 0.41f, 0.28f),
		Color(0.45f, 0.3f, 0.21f), Color(0.33f, 0.22f, 0.16f) };
	return t[((i % 6) + 6) % 6];
}

Color CharLib::hair_tone(int i) {
	static const Color t[5] = { Color(0.06f, 0.05f, 0.04f), Color(0.2f, 0.12f, 0.07f), Color(0.42f, 0.28f, 0.14f), Color(0.75f, 0.6f, 0.35f), Color(0.12f, 0.1f, 0.1f) };
	return t[((i % 5) + 5) % 5];
}

} // namespace pm
