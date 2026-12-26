#include "nav.h"
#include "app.h"
#include "game_data.h"
#include "match/match.h"
#include "ui_kit.h"

#include <godot_cpp/classes/base_button.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_joypad_button.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/viewport.hpp>

using namespace godot;

namespace pm {

void PMNav::_ready() {
	kit::full_rect(this);
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	set_process_input(true);
}

// the top dialog of the current screen, or the screen itself; nothing during open play
Control *PMNav::nav_root() const {
	PMApp *a = PMApp::singleton;
	if (!a || !a->get_current()) return nullptr;
	PMMatch *m = Object::cast_to<PMMatch>(a->get_current());
	Control *r = m ? m->nav_root() : Object::cast_to<Control>(a->get_current());
	if (!r || m) return r;
	for (int i = r->get_child_count() - 1; i >= 0; i--) {
		Control *c = Object::cast_to<Control>(r->get_child(i));
		if (c && c->has_meta("pm_modal") && !c->is_queued_for_deletion()) return c;
	}
	return r;
}

void PMNav::collect(Node *n, std::vector<Control *> &out) const {
	for (int i = 0; i < n->get_child_count(); i++) {
		Control *c = Object::cast_to<Control>(n->get_child(i));
		if (!c || !c->is_visible() || c->is_queued_for_deletion()) continue;
		BaseButton *b = Object::cast_to<BaseButton>(c);
		if ((b && !b->is_disabled()) || c->has_meta("pm_click")) out.push_back(c);
		collect(c, out);
	}
}

Control *PMNav::selected() const {
	Control *c = sel_id ? Object::cast_to<Control>(ObjectDB::get_instance(sel_id)) : nullptr;
	Control *r = nav_root();
	return c && r && c->is_visible_in_tree() && !c->is_queued_for_deletion() && r->is_ancestor_of(c) ? c : nullptr;
}

void PMNav::move(int d) {
	Control *r = nav_root();
	if (!r) return;
	std::vector<Control *> all;
	collect(r, all);
	if (all.empty()) return;
	Control *cur = selected(), *best = nullptr;
	if (!cur) {
		// start from the first button of the page body, not from "back"
		float by = 1e9f;
		for (auto *c : all) {
			Rect2 q = c->get_global_rect();
			float s = q.position.y + q.position.x * 0.3f + (q.position.y < 80.f ? 2000.f : 0.f);
			if (s < by) {
				by = s;
				best = c;
			}
		}
	} else {
		static const Vector2 dv[4] = { Vector2(0, -1), Vector2(0, 1), Vector2(-1, 0), Vector2(1, 0) };
		Rect2 a = cur->get_global_rect();
		float bs = 1e9f;
		for (auto *c : all) {
			if (c == cur) continue;
			Rect2 b = c->get_global_rect();
			if (b.size.x < 2 || b.encloses(a) || a.encloses(b)) continue;
			// distance between the facing edges, plus a penalty for being off to the side
			float along, off;
			if (d < 2) {
				along = d == 0 ? a.get_center().y - b.get_center().y : b.get_center().y - a.get_center().y;
				off = std::max(0.f, std::max((float)(b.position.x - a.get_end().x), (float)(a.position.x - b.get_end().x)));
				if (off == 0.f) off = 0.12f * std::fabs(a.get_center().x - b.get_center().x);
				else off = off * 2.f + 60.f;
			} else {
				along = (b.get_center() - a.get_center()).dot(dv[d]);
				off = std::max(0.f, std::max((float)(b.position.y - a.get_end().y), (float)(a.position.y - b.get_end().y)));
				if (off == 0.f) off = 0.12f * std::fabs(a.get_center().y - b.get_center().y);
				else off = off * 3.f + 60.f;
			}
			if (along < 4.f) continue;
			float s = along + off;
			if (s < bs) {
				bs = s;
				best = c;
			}
		}
	}
	if (!best) return;
	sel_id = best->get_instance_id();
	for (Node *p = best->get_parent(); p && p != r; p = p->get_parent()) {
		ScrollContainer *sc = Object::cast_to<ScrollContainer>(p);
		if (sc) sc->ensure_control_visible(best);
	}
}

void PMNav::activate() {
	Control *c = selected();
	if (!c) {
		move(1);
		return;
	}
	OptionButton *o = Object::cast_to<OptionButton>(c);
	if (o) { // step through the values instead of opening a list
		int n = o->get_item_count();
		if (n < 1) return;
		int i = (o->get_selected() + 1) % n;
		o->select(i);
		o->emit_signal("item_selected", i);
		return;
	}
	Vector2 p = c->get_global_rect().get_center();
	for (bool down : { true, false }) {
		Ref<InputEventMouseButton> mb;
		mb.instantiate();
		mb->set_button_index(MOUSE_BUTTON_LEFT);
		mb->set_pressed(down);
		mb->set_position(p);
		mb->set_global_position(p);
		mb->set_device(77);
		get_viewport()->push_input(mb, true);
	}
}

void PMNav::back() {
	PMApp *a = PMApp::singleton;
	PMMatch *m = Object::cast_to<PMMatch>(a->get_current());
	if (m) {
		m->close_pause();
		return;
	}
	Control *r = nav_root();
	if (r && r->has_meta("pm_modal")) {
		r->queue_free();
		return;
	}
	if (a->current_name != "menu" && a->current_name != "title") a->go_back();
}

void PMNav::_input(const Ref<InputEvent> &e) {
	Ref<InputEventMouseMotion> mm = e;
	Ref<InputEventMouseButton> mb = e;
	if ((mm.is_valid() && mm->get_relative().length() > 2.f) || (mb.is_valid() && mb->get_device() != 77)) {
		active = false;
		return;
	}
	PMApp *a = PMApp::singleton;
	if (!a || !nav_root()) return;
	int d = -1;
	bool ok = false, bk = false;
	Ref<InputEventKey> k = e;
	if (k.is_valid() && k->is_pressed()) {
		if (Object::cast_to<LineEdit>(get_viewport()->gui_get_focus_owner())) return; // typing a name
		switch (k->get_physical_keycode()) {
			case KEY_UP: d = 0; break;
			case KEY_DOWN: d = 1; break;
			case KEY_LEFT: d = 2; break;
			case KEY_RIGHT: d = 3; break;
			case KEY_ENTER:
			case KEY_KP_ENTER: ok = !k->is_echo(); break;
			case KEY_ESCAPE: bk = !k->is_echo(); break;
			default: return;
		}
	}
	Ref<InputEventJoypadButton> j = e;
	if (j.is_valid() && j->is_pressed()) {
		switch (j->get_button_index()) {
			case JOY_BUTTON_DPAD_UP: d = 0; break;
			case JOY_BUTTON_DPAD_DOWN: d = 1; break;
			case JOY_BUTTON_DPAD_LEFT: d = 2; break;
			case JOY_BUTTON_DPAD_RIGHT: d = 3; break;
			case JOY_BUTTON_START:
			case JOY_BUTTON_A: ok = true; break;
			case JOY_BUTTON_B: bk = true; break;
			default: return;
		}
	}
	if (d < 0 && !ok && !bk) return;
	get_viewport()->set_input_as_handled();
	if (a->current_name == "title") {
		if (ok) PMApp::go("menu");
		return;
	}
	bool was = active;
	active = true;
	if (bk) back();
	else if (ok) activate();
	else if (was || !selected()) move(d);
}

void PMNav::_process(double dd) {
	float delta = (float)dd;
	fps_n++;
	fps_t += delta;
	worst = std::max(worst, delta);
	if (fps_t >= 0.5f) {
		fps_show = fps_n / fps_t;
		fps_t = 0.f;
		fps_n = 0;
	}
	// the left stick works like the d-pad
	Input *in = Input::get_singleton();
	TypedArray<int> pads = in->get_connected_joypads();
	if (!pads.is_empty() && nav_root()) {
		float x = in->get_joy_axis(pads[0], JOY_AXIS_LEFT_X), y = in->get_joy_axis(pads[0], JOY_AXIS_LEFT_Y);
		int d = -1;
		if (std::fabs(y) > 0.55f && std::fabs(y) > std::fabs(x)) d = y < 0 ? 0 : 1;
		else if (std::fabs(x) > 0.55f) d = x < 0 ? 2 : 3;
		if (d < 0) {
			held = -1;
		} else if (d != held) {
			held = d;
			repeat_t = 0.38f;
			active = true;
			move(d);
		} else {
			repeat_t -= delta;
			if (repeat_t <= 0.f) {
				repeat_t = 0.13f;
				move(d);
			}
		}
	}
	queue_redraw();
}

void PMNav::_draw() {
	if (active) {
		Control *c = selected();
		if (c) {
			Rect2 r = c->get_global_rect().grow(4);
			Ref<StyleBoxFlat> sb = kit::sb(Color(kit::LIME, 0.08f), 16, 3, kit::LIME, 0);
			draw_style_box(sb, r);
		}
	}
	if (GameData::get().settings.show_fps) {
		String t = I((int)std::round(fps_show)) + " FPS";
		Ref<Font> f = kit::font_bold();
		if (f.is_null()) return;
		float w = f->get_string_size(t, HORIZONTAL_ALIGNMENT_LEFT, -1, 18).x;
		Vector2 p(get_size().x * 0.5f - w * 0.5f, 26);
		draw_rect(Rect2(p + Vector2(-10, -20), Vector2(w + 20, 28)), Color(0, 0, 0, 0.55f));
		draw_string(f, p, t, HORIZONTAL_ALIGNMENT_LEFT, -1, 18, fps_show > 50.f ? Color::html("a3e635") : (fps_show > 28.f ? Color::html("facc15") : Color::html("ef4444")));
	}
}

} // namespace pm
