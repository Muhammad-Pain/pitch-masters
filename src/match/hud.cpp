#include "hud.h"
#include "../game_data.h"
#include "../sfx.h"
#include "../ui_kit.h"
#include "match.h"

#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_joypad_button.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/input_event_screen_drag.hpp>
#include <godot_cpp/classes/input_event_screen_touch.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include "footballer.h"

using namespace godot;

namespace pm {

void PMHud::_ready() {
	kit::full_rect(this);
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	font = get_theme_default_font();
	bold = kit::font_bold();
	if (bold.is_null()) bold = font;
	desk = GameData::desktop_ui();
	controls = desk ? 0 : GameData::get().settings.controls;
	static const float al[3] = { 0.55f, 1.f, 1.5f };
	touch_alpha = al[GameData::get().settings.btn_alpha];
	joy_fixed = GameData::get().settings.joy_fixed;
}

bool PMHud::button_visible(const String &name) const { return controls < 2 || name == "sprint"; }

bool PMHud::screen_to_pitch(Vector2 sp, Vector3 &out) const {
	if (!m || !m->cam) return false;
	Vector3 o = m->cam->project_ray_origin(sp);
	Vector3 n = m->cam->project_ray_normal(sp);
	if (n.y > -0.02f) return false;
	float t = -o.y / n.y;
	out = o + n * t;
	out.y = 0.f;
	return true;
}

void PMHud::finish_gesture(Vector2 p) {
	float dt = (float)(Time::get_singleton()->get_ticks_msec() - ges_t0) / 1000.f;
	Vector2 d = p - ges_start;
	ges_index = -1;
	if (!m) return;
	if (d.length() < 26.f && dt < 0.4f) {
		Vector3 w;
		if (screen_to_pitch(p, w)) {
			m->local_action("tap:" + String::num(w.x, 2) + ":" + String::num(w.z, 2));
			fx_pos = p;
			fx_t = 0.5f;
			fx_swipe = false;
		}
	} else if (d.length() > 55.f && dt < 0.7f) {
		Vector3 a, b;
		if (screen_to_pitch(ges_start, a) && screen_to_pitch(p, b)) {
			Vector3 dir = b - a;
			float speed = d.length() / std::max(dt, 0.05f);
			float power = clampf(0.5f + d.length() / (get_size().y * 0.9f) + speed / 9000.f, 0.5f, 1.05f);
			m->local_action("swipe:" + String::num(dir.x, 3) + ":" + String::num(dir.z, 3), power);
			fx_from = ges_start;
			fx_pos = p;
			fx_t = 0.45f;
			fx_swipe = true;
		}
	}
}

void PMHud::rrect(Rect2 r, Color c, float radius, Color border, float bw) {
	Ref<StyleBoxFlat> sb;
	sb.instantiate();
	sb->set_bg_color(c);
	sb->set_corner_radius_all((int)radius);
	sb->set_corner_detail(6);
	if (bw > 0.f) {
		sb->set_border_width_all((int)bw);
		sb->set_border_color(border);
	}
	sb->set_anti_aliased(true);
	draw_style_box(sb, r);
}

void PMHud::text_b(Vector2 p, const String &t, int fs, Color c, float max_w) {
	float w = bold->get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x;
	while (max_w > 0.f && w > max_w && fs > 10) {
		fs -= 1;
		w = bold->get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x;
	}
	draw_string(bold, Vector2(p.x - w * 0.5f, p.y + fs * 0.36f), t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, c);
}

void PMHud::layout() {
	Vector2 s = get_size();
	if (!buttons.empty() && s == last_size) return;
	last_size = s;
	// four buttons under the right thumb; the labels change between attack and defence
	buttons["pass"] = { Vector2(s.x - 330, s.y - 118), 74.f, Color::html("38bdf8"), S("ПАС"), S("СМЕНА") };
	buttons["through"] = { Vector2(s.x - 300, s.y - 288), 74.f, Color::html("4ade80"), S("РАЗРЕЗ"), S("ПОМОЩЬ") };
	buttons["shoot"] = { Vector2(s.x - 126, s.y - 322), 74.f, Color::html("fb7185"), S("УДАР"), S("ПОДКАТ") };
	buttons["sprint"] = { Vector2(s.x - 138, s.y - 134), 88.f, Color::html("facc15"), S("РЫВОК"), S("ПРЕССИНГ") };
	static const float sz[3] = { 0.84f, 1.f, 1.16f };
	float k = desk ? 0.72f : sz[GameData::get().settings.btn_size]; // on a computer they are hints for the keys
	for (auto &kv : buttons) {
		kv.second.pos = s + (kv.second.pos - s) * k;
		kv.second.r *= k;
	}
}

Rect2 PMHud::pause_rect() const { return Rect2(Vector2(get_size().x - 78, 16), Vector2(60, 52)); }
Rect2 PMHud::auto_rect() const { return Rect2(Vector2(get_size().x - 236, 16), Vector2(146, 52)); }

void PMHud::banner(const String &t, Color c, float dur) {
	banner_text = t;
	banner_color = c;
	banner_t = dur;
}

void PMHud::_process(double delta) {
	layout();
	if (banner_t > 0.f) banner_t -= (float)delta;
	if (hint_t > 0.f) hint_t -= (float)delta;
	keyboard();
	queue_redraw();
}

static int first_pad() {
	TypedArray<int> p = Input::get_singleton()->get_connected_joypads();
	return p.is_empty() ? -1 : (int)p[0];
}

bool PMHud::act_held(int a) const {
	Input *in = Input::get_singleton();
	const Settings &st = GameData::get().settings;
	if (st.keys[a] && in->is_physical_key_pressed((Key)st.keys[a])) return true;
	int id = first_pad(), c = st.pads[a];
	if (id < 0 || c < 0) return false;
	if (c >= 100) return in->get_joy_axis(id, c == 100 ? JOY_AXIS_TRIGGER_LEFT : JOY_AXIS_TRIGGER_RIGHT) > 0.4f;
	return in->is_joy_button_pressed(id, (JoyButton)c);
}

void PMHud::keyboard() {
	if (overlay || !m) return;
	Input *in = Input::get_singleton();
	Vector2 k;
	if (act_held(ACT_LEFT) || in->is_physical_key_pressed(KEY_LEFT)) k.x -= 1;
	if (act_held(ACT_RIGHT) || in->is_physical_key_pressed(KEY_RIGHT)) k.x += 1;
	if (act_held(ACT_UP) || in->is_physical_key_pressed(KEY_UP)) k.y += 1;
	if (act_held(ACT_DOWN) || in->is_physical_key_pressed(KEY_DOWN)) k.y -= 1;
	k = k.length() > 0 ? k.normalized() : Vector2();
	int id = first_pad();
	if (id >= 0) {
		Vector2 st(in->get_joy_axis(id, JOY_AXIS_LEFT_X), -in->get_joy_axis(id, JOY_AXIS_LEFT_Y));
		if (st.length() > 0.22f) {
			k = st.limit_length(1.f);
			pad_used = true;
		}
		for (int i = 0; i < 2; i++) { // triggers are axes: turn them into presses
			bool on = in->get_joy_axis(id, i == 0 ? JOY_AXIS_TRIGGER_LEFT : JOY_AXIS_TRIGGER_RIGHT) > 0.4f;
			if (on != trig_was[i]) {
				trig_was[i] = on;
				pad_code(100 + i, on);
			}
		}
		// flick of the right stick = feint
		Vector2 rs(in->get_joy_axis(id, JOY_AXIS_RIGHT_X), in->get_joy_axis(id, JOY_AXIS_RIGHT_Y));
		bool on = rs.length() > 0.7f;
		if (on && !rs_was) act(ACT_FEINT, true);
		rs_was = on;
	}
	if (joy_index == -1 && !test_joy) joy_vec = k;
	m->local_move(joy_vec);
	// the big button: sprint with the ball, pressing without it (your player hunts the ball by himself)
	bool big = btn_touch.count("sprint") || in->is_physical_key_pressed(KEY_SHIFT) || act_held(ACT_SPRINT);
	key_on["sprint"] = big;
	m->local_sprint(big);
	m->local_press(!m->local_attack() && big);
}

void PMHud::key_action(const String &name, bool on) {
	if (on && m->in_intro()) {
		m->skip_intro();
		return;
	}
	if (on && m->replay) {
		if (m->mode != "pvp") m->skip_replay();
		return;
	}
	key_on[name] = on;
	if (on) press(name);
	else release(name);
}

void PMHud::act(int a, bool on) {
	switch (a) {
		case ACT_PASS: key_action("pass", on); break;
		case ACT_THROUGH: key_action("through", on); break;
		case ACT_SHOOT: key_action("shoot", on); break;
		case ACT_LOB:
			if (on) key_action("lob", true);
			break;
		case ACT_FEINT:
			if (on && !m->replay) m->local_action("feint");
			break;
		case ACT_FINESSE:
			if (on && shoot_hold >= 0.f) shoot_fin = true;
			break;
		case ACT_AUTO:
			if (on) {
				m->toggle_auto();
				PMSfx::p("click");
			}
			break;
		case ACT_PAUSE:
			if (on) open_pause();
			break;
		default: break;
	}
}

void PMHud::pad_code(int code, bool on) {
	pad_used = true;
	if (overlay) {
		if (on && code == GameData::get().settings.pads[ACT_PAUSE]) close_overlay();
		if (on) return;
	}
	for (int a = 0; a < ACT_N; a++)
		if (GameData::get().settings.pads[a] == code) act(a, on);
}

void PMHud::_unhandled_key_input(const Ref<InputEvent> &e) {
	if (!m) return;
	Ref<InputEventKey> k = e;
	if (k.is_null() || k->is_echo()) return;
	bool on = k->is_pressed();
	Key c = k->get_physical_keycode();
	if (overlay) {
		if (on && (int)c == GameData::get().settings.keys[ACT_PAUSE]) close_overlay();
		if (on) return; // releases still go through, so no button stays held
	}
	if (on) pad_used = false;
	if (on && (c == KEY_SPACE || c == KEY_ENTER)) {
		if (m->in_intro()) m->skip_intro();
		else if (m->replay && m->mode != "pvp") m->skip_replay();
	}
	for (int a = 0; a < ACT_N; a++)
		if (GameData::get().settings.keys[a] == (int)c) act(a, on);
}

void PMHud::_input(const Ref<InputEvent> &e) {
	if (!m) return;
	Ref<InputEventJoypadButton> jb = e;
	if (jb.is_valid()) {
		pad_code(jb->get_button_index(), jb->is_pressed());
		if (!overlay) get_viewport()->set_input_as_handled();
		return;
	}
	if (overlay) return;
	Ref<InputEventScreenTouch> st = e;
	if (st.is_valid()) {
		touch(st->get_index(), st->get_position(), st->is_pressed());
		return;
	}
	Ref<InputEventScreenDrag> sd = e;
	if (sd.is_valid()) {
		drag(sd->get_index(), sd->get_position());
		return;
	}
	Ref<InputEventMouseButton> mb = e;
	if (mb.is_valid() && mb->get_device() != InputEvent::DEVICE_ID_EMULATION && mb->get_button_index() == MOUSE_BUTTON_LEFT) {
		touch(99, mb->get_position(), mb->is_pressed());
		return;
	}
	Ref<InputEventMouseMotion> mm = e;
	if (mm.is_valid() && mm->get_device() != InputEvent::DEVICE_ID_EMULATION && (joy_index == 99 || ges_index == 99)) drag(99, mm->get_position());
}

void PMHud::touch(int index, Vector2 p, bool pressed) {
	if (pressed && m->in_intro()) {
		m->skip_intro();
		get_viewport()->set_input_as_handled();
		return;
	}
	if (pressed && m->replay && m->mode != "pvp") {
		m->skip_replay();
		get_viewport()->set_input_as_handled();
		return;
	}
	if (pressed) {
		if (pause_rect().has_point(p)) {
			open_pause();
			get_viewport()->set_input_as_handled();
			return;
		}
		if (auto_rect().has_point(p)) {
			m->toggle_auto();
			PMSfx::p("click");
			get_viewport()->set_input_as_handled();
			return;
		}
		String hit;
		float hd = 1.3f;
		for (auto &kv : buttons) {
			float k = p.distance_to(kv.second.pos) / kv.second.r;
			if (button_visible(kv.first) && k < hd) {
				hd = k;
				hit = kv.first;
			}
		}
		if (!hit.is_empty()) {
			btn_touch[hit] = index;
			if (hit == "pass" || hit == "through") {
				pass_finger = index;
				pass_from = p;
			} else if (hit == "shoot") {
				shoot_finger = index;
				shoot_from = p;
			} else if (hit == "sprint") {
				sprint_finger = index;
				sprint_from = p;
			}
			press(hit);
			get_viewport()->set_input_as_handled();
			return;
		}
		if (controls >= 1 && ges_index == -1 && p.x > get_size().x * 0.42f && p.y > 90.f && !m->local_auto()) {
			ges_index = index;
			ges_start = p;
			ges_cur = p;
			ges_t0 = Time::get_singleton()->get_ticks_msec();
			get_viewport()->set_input_as_handled();
			return;
		}
		if (p.x < get_size().x * 0.52f && joy_index == -1 && p.y > get_size().y * 0.25f) {
			joy_index = index;
			joy_center = joy_fixed ? Vector2(200, get_size().y - 170) : p;
			joy_vec = Vector2();
			test_joy = false;
			get_viewport()->set_input_as_handled();
		}
	} else {
		if (index == ges_index) finish_gesture(p);
		if (index == joy_index) {
			joy_index = -1;
			joy_vec = Vector2();
		}
		std::vector<String> rel;
		for (auto &kv : btn_touch)
			if (kv.second == index) rel.push_back(kv.first);
		for (auto &n : rel) {
			btn_touch.erase(n);
			release(n);
		}
		if (index == pass_finger) pass_finger = -1;
		if (index == shoot_finger) shoot_finger = -1;
		if (index == sprint_finger) sprint_finger = -1;
	}
}

void PMHud::drag(int index, Vector2 p) {
	if (index == ges_index) {
		ges_cur = p;
		return;
	}
	if (index == pass_finger && pass_hold >= 0.f && pass_from.y - p.y > 34.f) {
		fire_pass(true);
		return;
	}
	if (index == shoot_finger && shoot_from.y - p.y > 34.f) {
		shoot_fin = shoot_hold >= 0.f; // flick up while charging = curled shot
		return;
	}
	if (index == sprint_finger && sprint_from.distance_to(p) > 40.f) {
		sprint_finger = -1; // a flick from the sprint button = feint
		m->local_action("feint");
		return;
	}
	if (index != joy_index) return;
	Vector2 d = p - joy_center;
	if (d.length() > JOY_R) {
		if (!joy_fixed) joy_center = p - d.normalized() * JOY_R;
		d = d.normalized() * JOY_R;
	}
	Vector2 v = d / JOY_R;
	v.y = -v.y;
	joy_vec = v.length() > 0.18f ? v : Vector2();
	get_viewport()->set_input_as_handled();
}

void PMHud::fire_pass(bool lob) {
	if (pass_hold < 0.f || !m) return;
	String n = pass_name;
	pass_hold = -1.f;
	m->local_action(lob ? String("lob") : n);
}

void PMHud::press(const String &name) {
	if (!m) return;
	bool att = m->local_attack();
	if (name == "shoot") {
		if (!att) m->local_action("slide");
		else if (m->local_far()) m->local_action("shoot", 0.8f); // clearance
		else {
			shoot_hold = 0.f;
			shoot_fin = false;
		}
	} else if (name == "pass" || name == "through") {
		if (att) {
			// played on release; a flick upwards on the button makes it a high ball
			pass_name = name;
			pass_hold = 0.f;
		} else if (name == "pass") {
			m->local_action("pass"); // change player
		} else {
			tpress_on = true;
			m->local_action("tpress_on");
		}
	} else if (name == "lob") {
		m->local_action("lob");
	}
}

void PMHud::release(const String &name) {
	if (!m) return;
	if (name == "through" && tpress_on) {
		tpress_on = false;
		m->local_action("tpress_off");
	}
	if (name == pass_name && pass_hold >= 0.f) fire_pass(false);
	if (name == "shoot" && shoot_hold >= 0.f) {
		float power = clampf(0.45f + shoot_hold * 0.75f, 0.45f, 1.05f);
		shoot_hold = -1.f;
		m->local_action(shoot_fin || act_held(ACT_FINESSE) ? "finesse" : "shoot", power);
	}
}

void PMHud::_physics_process(double delta) {
	if (pass_hold >= 0.f) {
		pass_hold += (float)delta;
		if (pass_hold > 0.18f && pass_finger < 0) fire_pass(false);
		else if (pass_hold > 0.28f) fire_pass(false);
	}
	if (fx_t > 0.f) fx_t -= (float)delta;
	if (shoot_hold >= 0.f) {
		shoot_hold += (float)delta;
		if (shoot_hold > 1.2f) release("shoot");
	}
}

void PMHud::close_overlay() {
	if (!overlay || !overlay_box) return;
	kit::close_modal(overlay_box);
	overlay = nullptr;
	overlay_box = nullptr;
	if (m && m->can_pause()) m->set_paused(false);
}

void PMHud::open_pause() {
	if (overlay || !m) return;
	if (!m->can_pause()) {
		confirm_exit();
		return;
	}
	m->set_paused(true);
	VBoxContainer *v = kit::modal(this, 520);
	overlay = Object::cast_to<Control>((Object *)v->get_meta("modal_root"));
	overlay_box = v;
	v->add_child(kit::label(S("Пауза"), 40, kit::TEXT, HORIZONTAL_ALIGNMENT_CENTER));
	Button *b1 = kit::button(S("Продолжить"), kit::BLUE, 28);
	b1->connect("pressed", Fn(b1, [this] { close_overlay(); }));
	v->add_child(b1);
	Button *b2 = kit::button(S("Выйти из матча"), kit::PANEL2, 26);
	b2->connect("pressed", Fn(b2, [this] { m->exit_match(); }));
	v->add_child(b2);
	const Settings &st = GameData::get().settings;
	auto kl = [&](int a) { return pad_used ? pad_label(st.pads[a]) : key_label(st.keys[a]); };
	String help = desk || pad_used
			? kl(ACT_PASS) + S(" — пас    ") + kl(ACT_THROUGH) + S(" — разрез    ") + kl(ACT_LOB) + S(" — навес    ") + kl(ACT_SHOOT) + S(" — удар (держать)\n") + kl(ACT_FINESSE) + S(" + удар — кручёный    ") + kl(ACT_FEINT) + S(" — финт    ") + kl(ACT_SPRINT) + S(" — рывок / прессинг")
			: S("Удар — держите для силы, свайп вверх — кручёный.\nСвайп вверх по ПАС — навес. Свайп по РЫВОК — финт.\nПРЕССИНГ — держите, игрок сам отбирает мяч.");
	v->add_child(kit::label(help, 20, kit::MUTED, HORIZONTAL_ALIGNMENT_CENTER));
}

void PMHud::confirm_exit() {
	VBoxContainer *v = kit::modal(this, 560);
	overlay = Object::cast_to<Control>((Object *)v->get_meta("modal_root"));
	overlay_box = v;
	v->add_child(kit::label(S("Покинуть PvP-матч?"), 34, kit::TEXT, HORIZONTAL_ALIGNMENT_CENTER));
	HBoxContainer *h = kit::hbox(14);
	Button *no = kit::button(S("Остаться"), kit::BLUE, 26);
	no->set_h_size_flags(SIZE_EXPAND_FILL);
	no->connect("pressed", Fn(no, [this] { close_overlay(); }));
	Button *yes = kit::button(S("Выйти"), kit::RED, 26);
	yes->set_h_size_flags(SIZE_EXPAND_FILL);
	yes->connect("pressed", Fn(yes, [this] { m->exit_match(); }));
	h->add_child(no);
	h->add_child(yes);
	v->add_child(h);
}

void PMHud::on_back() {
	if (!overlay) open_pause();
}

// ------------------------------------------------------------------ drawing
void PMHud::text_c(Vector2 p, const String &t, int fs, Color c) {
	float w = font->get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x;
	draw_string(font, Vector2(p.x - w * 0.5f, p.y + fs * 0.35f), t, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, c);
}

void PMHud::draw_badge(Vector2 c, float r, int team) {
	Ref<Texture2D> tex = GameData::get().logo_texture(m->teams[team].logo);
	if (tex.is_valid()) {
		draw_texture_rect(tex, Rect2(c - Vector2(r, r), Vector2(r * 2, r * 2)), false);
		return;
	}
	draw_circle(c, r, Color(0.02f, 0.04f, 0.1f));
	draw_circle(c, r * 0.85f, m->team_colors[team]);
}

void PMHud::_draw() {
	if (!m) return;
	Vector2 s = get_size();
	const Color glass(0.03f, 0.05f, 0.12f, 0.72f);
	if (m->in_intro()) {
		draw_intro();
		return;
	}
	// ---- scoreboard (top-left, broadcast style)
	{
		float x = 18, y = 16, h = 52;
		float tw = 86, sw = 92, cw = 74;
		float w = 8 + 40 + tw + sw + tw + 40 + 8;
		rrect(Rect2(Vector2(x, y), Vector2(w + cw + 6, h)), glass, 14, Color(1, 1, 1, 0.08f), 1);
		draw_rect(Rect2(Vector2(x + 6, y + h - 5), Vector2(w * 0.5f - 6, 3)), m->team_colors[0]);
		draw_rect(Rect2(Vector2(x + w * 0.5f, y + h - 5), Vector2(w * 0.5f - 6, 3)), m->team_colors[1]);
		draw_badge(Vector2(x + 28, y + h * 0.5f), 17, 0);
		text_b(Vector2(x + 48 + tw * 0.5f, y + h * 0.5f - 1), m->teams[0].shrt, 22, kit::TEXT, tw - 6);
		rrect(Rect2(Vector2(x + 48 + tw, y + 7), Vector2(sw, h - 14)), Color(1, 1, 1, 0.95f), 9);
		text_b(Vector2(x + 48 + tw + sw * 0.5f, y + h * 0.5f - 1), I(m->score[0]) + "  " + I(m->score[1]), 26, Color(0.04f, 0.06f, 0.12f));
		text_b(Vector2(x + 48 + tw + sw + tw * 0.5f, y + h * 0.5f - 1), m->teams[1].shrt, 22, kit::TEXT, tw - 6);
		draw_badge(Vector2(x + w - 28, y + h * 0.5f), 17, 1);
		draw_line(Vector2(x + w + 2, y + 10), Vector2(x + w + 2, y + h - 10), Color(1, 1, 1, 0.15f), 1.f);
		text_b(Vector2(x + w + 4 + cw * 0.5f, y + h * 0.5f - 1), m->clock_text(), 22, kit::LIME);
	}
	// ---- radar (bottom centre)
	float rw = 186.f, rh = 120.f;
	Rect2 rr(Vector2(s.x * 0.5f - rw * 0.5f, s.y - rh - 14), Vector2(rw, rh));
	rrect(rr.grow(4), Color(0.02f, 0.06f, 0.05f, 0.55f), 12, Color(1, 1, 1, 0.12f), 1);
	draw_rect(rr, Color(1, 1, 1, 0.28f), false, 1.f);
	draw_line(Vector2(rr.get_center().x, rr.position.y), Vector2(rr.get_center().x, rr.get_end().y), Color(1, 1, 1, 0.28f), 1.f);
	draw_arc(rr.get_center(), rh * 0.13f, 0, Math_TAU, 24, Color(1, 1, 1, 0.28f), 1.f);
	for (float sx : { -1.f, 1.f }) {
		float bx = sx < 0 ? rr.position.x : rr.get_end().x - rw * 0.157f;
		draw_rect(Rect2(Vector2(bx, rr.get_center().y - rh * 0.3f), Vector2(rw * 0.157f, rh * 0.6f)), Color(1, 1, 1, 0.28f), false, 1.f);
	}
	float flip = m->view_side();
	const int *cc = m->is_client ? m->client_ctrl : m->ctrl;
	Footballer *mine = nullptr;
	for (auto *p : m->players) {
		Vector2 v(p->pos.x * flip / 52.5f, p->pos.z * flip / 34.f);
		Vector2 sp = rr.get_center() + Vector2(v.x * rw * 0.5f, v.y * rh * 0.5f);
		bool ctl = p->team == m->local_team && cc[m->local_team] == p->gid;
		if (ctl) mine = p;
		Color col = p->team == m->local_team ? Color::html("38bdf8") : Color::html("f87171");
		draw_circle(sp, ctl ? 4.5f : 3.3f, col);
		if (ctl) draw_arc(sp, 7, 0, Math_TAU, 14, Color::html("ffe14d"), 2.f);
	}
	Vector3 bp = m->ball_pos;
	draw_circle(rr.get_center() + Vector2(bp.x * flip / 52.5f * rw * 0.5f, bp.z * flip / 34.f * rh * 0.5f), 3.f, Color(1, 1, 1));
	// ---- controlled player: stamina + power gauges under the feet
	bool on = m->local_auto();
	if (mine && m->cam && !m->replay && !overlay) {
		Vector3 wp = mine->pos;
		if (!m->cam->is_position_behind(wp)) {
			Vector2 sp = m->cam->unproject_position(wp) + Vector2(0, 14);
			float bw = 56;
			rrect(Rect2(sp - Vector2(bw * 0.5f + 2, 2), Vector2(bw + 4, 8)), Color(0, 0, 0, 0.55f), 4);
			float st = clampf(mine->stamina, 0.f, 1.f);
			Color sc = st > 0.5f ? Color::html("a3e635") : (st > 0.25f ? Color::html("facc15") : Color::html("ef4444"));
			rrect(Rect2(sp - Vector2(bw * 0.5f, 0), Vector2(bw * st, 4)), sc, 2);
			if (shoot_hold >= 0.f) {
				float pw = clampf(0.45f + shoot_hold * 0.75f, 0.45f, 1.05f);
				float frac = clampf((pw - 0.45f) / 0.6f, 0.f, 1.f);
				Vector2 pp = sp + Vector2(0, 12);
				float pwid = 90;
				rrect(Rect2(pp - Vector2(pwid * 0.5f + 2, 2), Vector2(pwid + 4, 12)), Color(0, 0, 0, 0.6f), 5);
				Color pc = frac < 0.7f ? Color::html("facc15") : (frac < 0.92f ? Color::html("fb923c") : Color::html("ef4444"));
				rrect(Rect2(pp - Vector2(pwid * 0.5f, 0), Vector2(pwid * frac, 8)), pc, 4);
			}
		}
	}
	// ---- your own player (card with a personal photo) under the scoreboard
	if (mine && !mine->data.photo.is_empty() && !m->replay) {
		Ref<Texture2D> ph = kit::photo_tex(mine->data.photo);
		if (ph.is_valid()) {
			Vector2 o(18, 76);
			float nw = bold->get_string_size(mine->data.name, HORIZONTAL_ALIGNMENT_LEFT, -1, 20).x;
			rrect(Rect2(o, Vector2(66 + nw + 18, 56)), glass, 28, Color(kit::LIME, 0.6f), 1.5f);
			draw_texture_rect(ph, Rect2(o + Vector2(4, 4), Vector2(48, 48)), false);
			draw_arc(o + Vector2(28, 28), 24, 0, Math_TAU, 32, kit::LIME, 2.f, true);
			draw_string(bold, o + Vector2(62, 35), mine->data.name, HORIZONTAL_ALIGNMENT_LEFT, -1, 20, Color(1, 1, 1));
		}
	}
	// ---- top-right: AUTO pill + pause
	Rect2 ar = auto_rect();
	rrect(ar, on ? Color(0.13f, 0.77f, 0.37f, 0.92f) : glass, 26, on ? Color::html("86efac") : Color(1, 1, 1, 0.18f), 1.5f);
	draw_circle(ar.position + Vector2(24, ar.size.y * 0.5f), 6, on ? Color(1, 1, 1) : Color(1, 1, 1, 0.4f));
	text_b(ar.get_center() + Vector2(10, 0), on ? S("АВТО ВКЛ") : S("АВТО"), 20, Color(1, 1, 1), ar.size.x - 46);
	Rect2 pr = pause_rect();
	rrect(pr, glass, 26, Color(1, 1, 1, 0.18f), 1.5f);
	draw_rect(Rect2(pr.get_center() + Vector2(-9, -11), Vector2(6, 22)), Color(1, 1, 1));
	draw_rect(Rect2(pr.get_center() + Vector2(3, -11), Vector2(6, 22)), Color(1, 1, 1));
	// ---- replay badge
	if (m->replay) {
		Rect2 rb(Vector2(s.x - 210, 82), Vector2(192, 42));
		rrect(rb, Color(0.86f, 0.12f, 0.2f, 0.9f), 10);
		draw_circle(rb.position + Vector2(22, 21), 6, Color(1, 1, 1));
		text_b(rb.get_center() + Vector2(10, 0), S("ПОВТОР"), 22, Color(1, 1, 1));
		if (m->mode != "pvp") text_b(Vector2(s.x * 0.5f, s.y - 190), S("Нажмите, чтобы пропустить"), 20, Color(1, 1, 1, 0.75f));
	}
	if (!overlay && !m->replay) {
		// ---- joystick
		Vector2 c = joy_index != -1 ? joy_center : Vector2(200, s.y - 170);
		bool active = joy_index != -1;
		if (active || (!desk && joy_vec.length() > 0.01f)) {
			Vector2 kn = c + Vector2(joy_vec.x, -joy_vec.y) * JOY_R;
			draw_circle(c, JOY_R * 0.86f, Color(0.02f, 0.06f, 0.03f, 0.42f));
			draw_circle(kn + Vector2(0, 4), 52, Color(0, 0, 0, 0.25f));
			draw_circle(kn, 50, Color(0.93f, 0.95f, 0.94f, 0.95f));
			draw_circle(kn, 36, Color(0.84f, 0.87f, 0.85f, 0.95f));
		} else if (!on && !desk) {
			draw_arc(c, 62, 0, Math_TAU, 40, Color(1, 1, 1, 0.16f), 2.f, true); // where the thumb goes
		}
		// ---- four action buttons
		bool att = m->local_attack(), far = m->local_far();
		for (auto &kv : buttons) {
			if (!button_visible(kv.first)) continue;
			const Btn &b = kv.second;
			bool pr2 = btn_touch.count(kv.first) > 0 || key_on[kv.first];
			float a = (on ? 0.3f : 1.f) * (desk ? 1.f : std::min(1.f, touch_alpha));
			float ab = desk ? 1.f : std::max(1.f, touch_alpha);
			float r = pr2 ? b.r * 0.95f : b.r;
			draw_circle(b.pos + Vector2(0, 4), r + 2, Color(0, 0, 0, 0.20f * a));
			draw_circle(b.pos, r, Color(0.05f, 0.24f, 0.13f, (pr2 ? 0.85f : std::min(0.9f, 0.50f * ab)) * a));
			draw_circle(b.pos + Vector2(0, -r * 0.10f), r * 0.86f, Color(0.16f, 0.46f, 0.27f, (pr2 ? 0.75f : 0.38f) * a));
			draw_arc(b.pos, r - 1.5f, 0, Math_TAU, 56, pr2 ? Color(b.color, 0.95f * a) : Color(1, 1, 1, 0.30f * a), pr2 ? 4.f : 2.f, true);
			String t = att ? b.label : b.alt;
			if (kv.first == "shoot" && att && far) t = S("ВЫНОС");
			text_b(b.pos + Vector2(0, 2), t, desk ? 17 : (kv.first == "sprint" ? 25 : 22), Color(1, 1, 1, a), r * 1.62f);
			if (desk || pad_used) {
				int ac = kv.first == "pass" ? ACT_PASS : kv.first == "through" ? ACT_THROUGH : kv.first == "shoot" ? ACT_SHOOT : ACT_SPRINT;
				const Settings &st = GameData::get().settings;
				String key = pad_used ? pad_label(st.pads[ac]) : key_label(st.keys[ac]);
				float kw = std::max(28.f, bold->get_string_size(key, HORIZONTAL_ALIGNMENT_LEFT, -1, 16).x + 16.f);
				Vector2 q = b.pos + Vector2(0, -r);
				rrect(Rect2(q - Vector2(kw * 0.5f, 13), Vector2(kw, 26)), Color(0.96f, 0.97f, 0.98f, 0.95f * a), 7);
				text_b(q, key, 16, Color(0.05f, 0.08f, 0.14f, a));
			} else if (att && (kv.first == "pass" || kv.first == "through")) {
				// flick up = high ball
				Vector2 q = b.pos + Vector2(0, -r * 0.62f);
				PackedVector2Array tri;
				tri.push_back(q + Vector2(-7, 5));
				tri.push_back(q + Vector2(7, 5));
				tri.push_back(q + Vector2(0, -5));
				draw_colored_polygon(tri, Color(1, 1, 1, 0.75f * a));
			}
		}
		if (desk && hint_t > 0.f) {
			const Settings &hs = GameData::get().settings;
			auto kl = [&](int a) { return pad_used ? pad_label(hs.pads[a]) : key_label(hs.keys[a]); };
			String ht = kl(ACT_LOB) + S(" — навес    ") + kl(ACT_FEINT) + S(" — финт    ") + kl(ACT_FINESSE) + S(" + удар — кручёный    ") + kl(ACT_AUTO) + S(" — авто");
			float ha = clampf(hint_t, 0.f, 1.f);
			float hw = bold->get_string_size(ht, HORIZONTAL_ALIGNMENT_LEFT, -1, 14).x;
			rrect(Rect2(Vector2(18, s.y - 52), Vector2(hw + 28, 36)), Color(0.03f, 0.05f, 0.12f, 0.72f * ha), 10);
			text_b(Vector2(32 + hw * 0.5f, s.y - 34), ht, 14, Color(1, 1, 1, ha));
		}
		// ---- gesture feedback
		if (ges_index != -1 && ges_cur.distance_to(ges_start) > 20.f) {
			draw_line(ges_start, ges_cur, Color(1, 1, 1, 0.55f), 6.f, true);
			draw_circle(ges_cur, 10, Color(1, 1, 1, 0.7f));
		}
		if (fx_t > 0.f) {
			float k = fx_t / 0.5f;
			if (fx_swipe) {
				draw_line(fx_from, fx_pos, Color(1, 0.9f, 0.3f, k), 8.f * k + 2.f, true);
			} else {
				draw_arc(fx_pos, 18 + (1.f - k) * 26.f, 0, Math_TAU, 32, Color(1, 1, 1, k), 3.f, true);
			}
		}
		if (controls == 2 && !on) text_b(Vector2(s.x * 0.72f, s.y - 40), S("Тап по игроку — пас • свайп к воротам — удар"), 15, Color(1, 1, 1, 0.55f));
		if (shoot_hold >= 0.f) {
			const Btn &sb = buttons["shoot"];
			float pw = clampf(0.45f + shoot_hold * 0.75f, 0.45f, 1.05f);
			float frac = clampf((pw - 0.45f) / 0.6f, 0.f, 1.f);
			draw_arc(sb.pos, sb.r + 10, -Math_PI * 0.5f, -Math_PI * 0.5f + Math_TAU * frac, 48, pw < 0.92f ? Color::html("facc15") : Color::html("ef4444"), 7.f);
		}
	}
	draw_halftime();
	// ---- event banner
	if (banner_t > 0.f && !banner_text.is_empty()) {
		float a = clampf(banner_t * 2.f, 0.f, 1.f);
		int fs = 84;
		float tw = bold->get_string_size(banner_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x;
		Vector2 c(s.x * 0.5f, s.y * 0.36f);
		float slide = clampf((2.6f - banner_t) * 6.f, 0.f, 1.f);
		float bw = (tw + 160) * slide;
		rrect(Rect2(Vector2(c.x - bw * 0.5f, c.y - 58), Vector2(bw, 108)), Color(0.02f, 0.04f, 0.1f, 0.78f * a), 18);
		Color bc = banner_color.get_luminance() < 0.25f ? banner_color.lightened(0.45f) : banner_color;
		draw_rect(Rect2(Vector2(c.x - bw * 0.5f + 12, c.y + 42), Vector2(bw - 24, 6)), Color(bc, a));
		if (slide > 0.6f) {
			draw_string_outline(bold, Vector2(c.x - tw * 0.5f, c.y + 26), banner_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, 8, Color(0, 0, 0, 0.6f * a));
			draw_string(bold, Vector2(c.x - tw * 0.5f, c.y + 26), banner_text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(1, 1, 1, a));
		}
	}
}

// line-ups shown during the flight before the kick-off
void PMHud::draw_intro() {
	Vector2 s = get_size();
	float t = m->intro_len - m->intro_t;
	float a = clampf(t * 2.f, 0.f, 1.f) * clampf(m->intro_t * 3.f, 0.f, 1.f);
	Color glass(0.03f, 0.05f, 0.12f, 0.80f * a);
	float w = 330, h = 452, y = (s.y - h) * 0.5f + 10;
	for (int k = 0; k < 2; k++) {
		float slide = 1.f - clampf((t - 0.25f) * 2.5f, 0.f, 1.f);
		slide = slide * slide * (w + 40);
		float x = k == 0 ? 26 - slide : s.x - w - 26 + slide;
		Color tc = m->team_colors[k].get_luminance() < 0.12f ? m->team_colors[k].lightened(0.35f) : m->team_colors[k];
		rrect(Rect2(Vector2(x, y), Vector2(w, h)), glass, 18, Color(1, 1, 1, 0.10f * a), 1);
		rrect(Rect2(Vector2(x, y), Vector2(w, 6)), Color(tc, a), 3);
		draw_badge(Vector2(x + 38, y + 44), 22, k);
		draw_string(bold, Vector2(x + 72, y + 52), m->teams[k].name, HORIZONTAL_ALIGNMENT_LEFT, w - 84, 24, Color(1, 1, 1, a));
		for (int i = 0; i < (int)m->squads[k].size() && i < 11; i++) {
			Footballer *p = m->squads[k][i];
			float ry = y + 98 + i * 31.f;
			float ra = a * clampf((t - 0.5f - i * 0.05f) * 4.f, 0.f, 1.f);
			text_b(Vector2(x + 36, ry - 6), I(p->data.num), 18, Color(tc.lightened(0.3f), ra));
			draw_string(bold, Vector2(x + 62, ry), p->data.name, HORIZONTAL_ALIGNMENT_LEFT, w - 140, 18, Color(1, 1, 1, ra));
			text_b(Vector2(x + w - 34, ry - 6), GameData::pos_ru(p->slot_pos), 14, Color(1, 1, 1, 0.55f * ra));
		}
	}
	rrect(Rect2(Vector2(s.x * 0.5f - 150, s.y - 116), Vector2(300, 66)), glass, 16);
	text_b(Vector2(s.x * 0.5f, s.y - 92), m->teams[0].shrt + S("  —  ") + m->teams[1].shrt, 26, Color(1, 1, 1, a));
	text_b(Vector2(s.x * 0.5f, s.y - 66), m->rainy ? S("Ночной матч • дождь") : S("Ночной матч • ясно"), 15, Color(kit::LIME, a));
	text_b(Vector2(s.x * 0.5f, s.y - 28), S("Пробел, кнопка или касание — пропустить"), 14, Color(1, 1, 1, 0.6f * a));
}

// match statistics while the teams rest
void PMHud::draw_halftime() {
	if (!m || m->is_client || m->state != PMMatch::HALF || m->state_t < 1.2f || overlay) return;
	float a = clampf((m->state_t - 1.2f) * 3.f, 0.f, 1.f);
	Vector2 s = get_size();
	float w = 560, h = 208, x = (s.x - w) * 0.5f, y = s.y * 0.36f + 74;
	rrect(Rect2(Vector2(x, y), Vector2(w, h)), Color(0.03f, 0.05f, 0.12f, 0.86f * a), 18, Color(1, 1, 1, 0.10f * a), 1);
	float tot = std::max(0.01f, m->poss_time[0] + m->poss_time[1]);
	int ps[2] = { 0, 0 }, tk[2] = { 0, 0 };
	for (auto *p : m->players) {
		ps[p->team] += p->st.passes_ok;
		tk[p->team] += p->st.tackles;
	}
	int po = (int)std::round(m->poss_time[0] / tot * 100.f);
	const int v[4][2] = { { po, 100 - po }, { m->shots[0], m->shots[1] }, { ps[0], ps[1] }, { tk[0], tk[1] } };
	const char *n[4] = { "Владение, %", "Удары", "Точные пасы", "Отборы" };
	for (int i = 0; i < 4; i++) {
		float ry = y + 34 + i * 46.f;
		text_b(Vector2(x + 48, ry), I(v[i][0]), 24, Color(1, 1, 1, a));
		text_b(Vector2(x + w - 48, ry), I(v[i][1]), 24, Color(1, 1, 1, a));
		text_b(Vector2(x + w * 0.5f, ry - 6), S(n[i]), 17, Color(1, 1, 1, 0.75f * a));
		float sum = std::max(1.f, (float)(v[i][0] + v[i][1])), bw = w - 190;
		float l = bw * v[i][0] / sum;
		rrect(Rect2(Vector2(x + 95, ry + 9), Vector2(bw, 6)), Color(1, 1, 1, 0.12f * a), 3);
		rrect(Rect2(Vector2(x + 95, ry + 9), Vector2(std::max(4.f, l), 6)), Color(kit::LIME, a), 3);
	}
}

} // namespace pm
