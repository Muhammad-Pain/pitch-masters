#include "app.h"
#include "match/match.h"
#include "game_data.h"
#include "match/stadium.h"
#include "match/footballer.h"
#include "match/charlib.h"
#include "nav.h"
#include "net.h"
#include "screens.h"
#include "sfx.h"
#include "ui_kit.h"

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/multiplayer_api.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/gradient_texture2d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/spot_light3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>

using namespace godot;

namespace pm {

PMApp *PMApp::singleton = nullptr;

void PMApp::_bind_methods() {
	ClassDB::bind_method(D_METHOD("show_screen", "name", "params"), &PMApp::show_screen);
	ClassDB::bind_method(D_METHOD("get_current"), &PMApp::get_current);
	ClassDB::bind_method(D_METHOD("debug_info"), &PMApp::debug_info);
	ClassDB::bind_method(D_METHOD("debug_photo", "card_id", "path", "open_crop"), &PMApp::debug_photo);
	ClassDB::bind_method(D_METHOD("debug_cam", "eye", "look"), &PMApp::debug_cam);
	ClassDB::bind_method(D_METHOD("debug_list_patches"), &PMApp::debug_list_patches);
	ClassDB::bind_method(D_METHOD("debug_install_patch", "path"), &PMApp::debug_install_patch);
	ClassDB::bind_method(D_METHOD("debug_activate_patch", "id"), &PMApp::debug_activate_patch);
	ClassDB::bind_method(D_METHOD("debug_install_example"), &PMApp::debug_install_example);
}

void PMApp::debug_cam(Vector3 eye, Vector3 look) {
	dbg_cam = true;
	dbg_eye = eye;
	dbg_look = look;
}

bool PMApp::debug_photo(int card_id, const String &path, bool open_crop) {
	Ref<Image> img = kit::image_from_file(path);
	if (img.is_null()) return false;
	if (open_crop) {
		Control *host = Object::cast_to<Control>(current);
		if (!host) return false;
		kit::crop_photo(host, card_id, img, nullptr);
		return true;
	}
	int side = std::min(img->get_width(), img->get_height());
	Ref<Image> sq = img->get_region(Rect2i((img->get_width() - side) / 2, (img->get_height() - side) / 2, side, side));
	String p = kit::save_photo(card_id, sq);
	if (p.is_empty()) return false;
	GameData::get().set_card_photo(card_id, p);
	return true;
}

Dictionary PMApp::debug_info() const {
	GameData &g = GameData::get();
	Dictionary d;
	d["coins"] = g.coins;
	if (!g.cards.empty()) d["first_card_id"] = g.squad.slots.empty() ? g.cards[0].id : g.squad.slots[g.squad.slots.size() - 1];
	d["cards"] = (int)g.cards.size();
	d["team_name"] = g.team_name;
	d["league_name"] = g.league.name;
	d["round"] = g.league.round;
	d["patch_active"] = g.patch.active;
	d["patch_name"] = g.patch.name;
	d["team_ovr"] = g.team_ovr();
	if (net) {
		d["net_active"] = net->active;
		d["net_connected"] = net->connected;
		d["net_remote"] = net->has_remote;
		d["net_status"] = net->last_status;
		d["net_peers"] = get_multiplayer()->get_peers().size();
		d["net_unique"] = get_multiplayer()->get_unique_id();
		d["fps_frames"] = (int64_t)Engine::get_singleton()->get_process_frames();
	}
	Array teams;
	for (auto &t : g.league.teams) {
		Dictionary td;
		td["name"] = t.name;
		td["strength"] = t.strength;
		td["logo"] = t.logo;
		td["players"] = (int)t.players.size();
		teams.push_back(td);
	}
	d["teams"] = teams;
	Array boards;
	for (auto &b : g.board_texts()) boards.push_back(b);
	d["boards"] = boards;
	return d;
}

Array PMApp::debug_list_patches() const {
	Array a;
	for (auto &p : GameData::get().list_patches()) {
		Dictionary d;
		d["id"] = p.id;
		d["name"] = p.name;
		d["teams"] = p.teams;
		d["has_logos"] = p.has_logos;
		a.push_back(d);
	}
	return a;
}

String PMApp::debug_install_patch(const String &path) {
	String id;
	String err = GameData::get().install_patch(path, id);
	return err.is_empty() ? id : String("ERROR: ") + err;
}

String PMApp::debug_activate_patch(const String &id) {
	String err = GameData::get().activate_patch(id);
	rebuild_backdrop();
	return err;
}

String PMApp::debug_install_example() {
	String id;
	String err = GameData::get().install_example_patch(id);
	return err.is_empty() ? id : String("ERROR: ") + err;
}

void PMApp::go(const String &name, const Dictionary &params) {
	if (!singleton) return;
	if (name == "match" && !params.has("net_role")) {
		Dictionary p = params.duplicate();
		p["intro"] = true; // only matches started from the menus; tests and network games start at once
		singleton->show_screen(name, p);
	} else {
		singleton->show_screen(name, params);
	}
}

void PMApp::_ready() {
	singleton = this;
	GameData::get().load();
	if (check_renderer()) return;
	sfx = memnew(PMSfx);
	sfx->set_name("Sfx");
	add_child(sfx);
	net = memnew(PMNet);
	net->set_name("Net");
	add_child(net);
	net->on_start_match = [](const Dictionary &p) { PMApp::go("match", p); };
	get_viewport()->set_embedding_subwindows(true);
	if (GameData::desktop_ui()) {
		apply_window(true);
		get_tree()->create_timer(0.3)->connect("timeout", Fn(this, [] { PMApp::apply_window(true); })); // macOS may clamp the first size
		get_viewport()->connect("size_changed", Fn(this, [] { PMApp::apply_quality(); }));
	}
	apply_quality();
	rebuild_backdrop();
	CanvasLayer *cl = memnew(CanvasLayer);
	cl->set_layer(90);
	add_child(cl);
	cl->add_child(memnew(PMNav));
	show_screen("title", Dictionary());
}

static const char *BOOT_FLAG = "user://renderer_start.flag";

void PMApp::restart_with(bool compat) {
	OS *os = OS::get_singleton();
	PackedStringArray a;
	if (compat) {
		a.push_back("--rendering-method");
		a.push_back("gl_compatibility");
	}
	a.push_back("--");
	a.push_back("--pm-restarted");
	os->set_restart_on_exit(true, a);
	singleton->get_tree()->quit();
}

// The Mac starts on the Metal renderer. The simple one is used when the player asked for it, or by itself
// when the previous start with Metal never got as far as showing a few seconds of picture.
bool PMApp::check_renderer() {
	if (!GameData::rd() || !OS::get_singleton()->has_feature("macos") || OS::get_singleton()->has_feature("editor")) return false;
	GameData &g = GameData::get();
	int tries = FileAccess::file_exists(BOOT_FLAG) ? (int)FileAccess::get_file_as_string(BOOT_FLAG).to_int() : 0;
	if (tries >= 2) { // two starts in a row without a picture
		DirAccess::remove_absolute(BOOT_FLAG);
		tries = 0;
		if (!g.settings.compat) {
			g.settings.compat = true;
			g.save();
		}
	}
	bool again = OS::get_singleton()->get_cmdline_user_args().has("--pm-restarted");
	if (g.settings.compat && !again) {
		restart_with(true);
		return true;
	}
	Ref<FileAccess> f = FileAccess::open(BOOT_FLAG, FileAccess::WRITE);
	if (f.is_valid()) f->store_string(I(tries + 1));
	return false;
}

PMApp::~PMApp() { free_hero(); }

float PMApp::dyn_scale = 1.f;

void PMApp::apply_window(bool first) {
	if (!GameData::desktop_ui()) return;
	DisplayServer *ds = DisplayServer::get_singleton();
	bool full = GameData::get().settings.fullscreen;
	if (full) {
		ds->window_set_mode(DisplayServer::WINDOW_MODE_FULLSCREEN);
		return;
	}
	if (ds->window_get_mode() == DisplayServer::WINDOW_MODE_FULLSCREEN) ds->window_set_mode(DisplayServer::WINDOW_MODE_WINDOWED);
	if (!first) return;
	// sizes are in real pixels, so on Retina screens the default 1280x720 would be a tiny window
	Rect2i area = ds->screen_get_usable_rect(ds->window_get_current_screen());
	if (area.size.x < 640 || area.size.y < 480) return;
	Vector2i sz(area.size.x * 9 / 10, area.size.y * 9 / 10);
	if (sz.x * 9 > sz.y * 16) sz.x = sz.y * 16 / 9;
	else sz.y = sz.x * 9 / 16;
	// through the Window node: it re-applies its own size after start and would undo a DisplayServer call
	Window *w = singleton->get_window();
	w->set_min_size(Vector2i(sz.x / 3, sz.y / 3));
	w->set_size(sz);
	w->set_position(area.position + (area.size - sz) / 2);
}

void PMApp::_unhandled_key_input(const Ref<InputEvent> &e) {
	Ref<InputEventKey> k = e;
	if (!GameData::desktop_ui() || k.is_null() || !k->is_pressed() || k->is_echo()) return;
	Key c = k->get_physical_keycode();
	if (c == KEY_F11 || c == KEY_F) {
		GameData &g = GameData::get();
		g.settings.fullscreen = DisplayServer::get_singleton()->window_get_mode() != DisplayServer::WINDOW_MODE_FULLSCREEN;
		g.save();
		apply_window();
	} else if (current_name == "title" && c == KEY_SPACE) {
		PMSfx::p("whistle", -8.f);
		go("menu");
	}
}

void PMApp::apply_quality() {
	if (!singleton || !singleton->is_inside_tree()) return;
	GameData &g = GameData::get();
	int q = g.eff_quality();
	Engine::get_singleton()->set_max_fps(g.settings.fps);
	Viewport *vp = singleton->get_viewport();
	// 3D is rendered at a fixed number of lines (menus stay at the native resolution)
	const float lines[4] = { 540.f, 720.f, 960.f, 1260.f };
	const float lod[4] = { 6.f, 3.f, 1.5f, 0.75f };
	DisplayServer *ds = DisplayServer::get_singleton();
	float win_h = (float)std::min(ds->window_get_size().x, ds->window_get_size().y);
	float scale3d = clampf(lines[q] / std::max(win_h, 1.f), 0.35f, 1.f) * dyn_scale;
	if (g.settings.sharp > 0) scale3d = g.settings.sharp / 100.f; // chosen by hand
	bool rd = GameData::rd();
	vp->set_scaling_3d_mode(rd && scale3d < 0.99f ? Viewport::SCALING_3D_MODE_FSR : Viewport::SCALING_3D_MODE_BILINEAR);
	vp->set_scaling_3d_scale(scale3d);
	if (ds->get_name() != "headless") {
		DisplayServer::VSyncMode vs = g.settings.vsync ? DisplayServer::VSYNC_ENABLED : DisplayServer::VSYNC_DISABLED;
		if (ds->window_get_vsync_mode() != vs) ds->window_set_vsync_mode(vs);
	}
	bool soft = RenderingServer::get_singleton()->get_video_adapter_name().contains("llvmpipe"); // test machines without a GPU
	vp->set_anisotropic_filtering_level(soft ? Viewport::ANISOTROPY_DISABLED : q >= 2 ? Viewport::ANISOTROPY_8X : (q == 1 ? Viewport::ANISOTROPY_4X : Viewport::ANISOTROPY_2X));
	vp->set_msaa_3d(q >= 3 ? Viewport::MSAA_4X : (q == 2 ? Viewport::MSAA_2X : Viewport::MSAA_DISABLED));
	if (rd) {
		vp->set_screen_space_aa(q >= 2 ? Viewport::SCREEN_SPACE_AA_FXAA : Viewport::SCREEN_SPACE_AA_DISABLED);
		RenderingServer::get_singleton()->directional_soft_shadow_filter_set_quality(q >= 3 ? RenderingServer::SHADOW_QUALITY_SOFT_MEDIUM : RenderingServer::SHADOW_QUALITY_SOFT_LOW);
	}
	vp->set_mesh_lod_threshold(lod[q]);
	RenderingServer::get_singleton()->directional_shadow_atlas_set_size(rd ? (q >= 3 ? 8192 : 4096) : (q >= 2 ? 4096 : 2048), true);
}

void PMApp::free_hero() {
	if (hero) {
		delete hero;
		hero = nullptr;
	}
}

void PMApp::build_showcase() {
	free_hero();
	GameData &g = GameData::get();
	showcase = memnew(Node3D);
	showcase->set_name("Showcase");
	backdrop->add_child(showcase);
	// soft blob under the feet
	Ref<StandardMaterial3D> sh;
	sh.instantiate();
	Ref<Gradient> gr;
	gr.instantiate();
	gr->set_color(0, Color(0, 0, 0, 0.55f));
	gr->set_color(1, Color(0, 0, 0, 0));
	Ref<GradientTexture2D> gt;
	gt.instantiate();
	gt->set_gradient(gr);
	gt->set_fill(GradientTexture2D::FILL_RADIAL);
	gt->set_fill_from(Vector2(0.5f, 0.5f));
	gt->set_fill_to(Vector2(1.f, 0.5f));
	sh->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, gt);
	sh->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	sh->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	sh->set_depth_draw_mode(BaseMaterial3D::DEPTH_DRAW_DISABLED);
	hero = new Footballer();
	hero->rid = R_FWD;
	Color shirt = html(g.shirt), shorts = html(g.shorts);
	KitColors kit = CharLib::team_kit(shirt, shorts, (int)g.team_name.hash());
	int num = 10;
	const Card *best = nullptr;
	for (auto &c : g.cards)
		if (!best || c.ovr > best->ovr) best = &c;
	if (best) num = best->num;
	uint32_t hsh = best ? (uint32_t)best->name.hash() : 7u;
	kit.skin = CharLib::skin_tone((int)(hsh % 3));
	kit.hair = CharLib::hair_tone((int)((hsh >> 8) % 2));
	kit.hair_style = (int)((hsh >> 12) % 3);
	kit.beard = ((hsh >> 16) % 3) != 0;
	CharLib::ornament_kit(kit);
	kit.captain = kit.cap = true;
	hero->setup(showcase, kit, num, sh);
	hero->pos = Vector3(0, 0, 0);
	hero->facing = (float)Math_PI * 0.5f - 0.38f; // three-quarter view towards the camera
	hero->animate(0.016f, 0.f);
	// key + rim lights
	SpotLight3D *key = memnew(SpotLight3D);
	key->set_position(Vector3(-2.5f, 5.5f, 4.5f));
	showcase->add_child(key);
	key->look_at(Vector3(0, 1.0f, 0), Vector3(0, 1, 0));
	key->set_param(Light3D::PARAM_ENERGY, GameData::rd() ? 2.6f : 0.55f);
	key->set_param(Light3D::PARAM_RANGE, 14.f);
	key->set_param(Light3D::PARAM_SPOT_ANGLE, 28.f);
	key->set_color(Color(1.f, 0.96f, 0.9f));
	OmniLight3D *rim = memnew(OmniLight3D);
	rim->set_position(Vector3(1.8f, 2.2f, -1.8f));
	rim->set_param(Light3D::PARAM_ENERGY, GameData::rd() ? 1.8f : 0.8f);
	rim->set_param(Light3D::PARAM_RANGE, 6.f);
	rim->set_color(Color(0.35f, 0.8f, 1.f));
	showcase->add_child(rim);
	hero_t = 0.f;
	hero_next = 6.f;
}

void PMApp::rebuild_backdrop() {
	free_hero();
	showcase = nullptr;
	if (backdrop) {
		backdrop->queue_free();
		backdrop = nullptr;
	}
	if (bg_image) {
		bg_image->queue_free();
		bg_image = nullptr;
	}
	backdrop = memnew(Node3D);
	backdrop->set_name("Backdrop");
	add_child(backdrop);
	move_child(backdrop, 0);
	stadium::build(backdrop, GameData::get().board_texts());
	bd_cam = memnew(Camera3D);
	bd_cam->set_fov(48);
	bd_cam->set_far(500);
	backdrop->add_child(bd_cam);
	bd_cam->set_current(true);
	build_showcase();
	const String &bg = GameData::get().patch.menu_background;
	if (!bg.is_empty()) {
		Ref<Image> img;
		img.instantiate();
		if (img->load(bg) == OK) {
			bg_image = memnew(TextureRect);
			bg_image->set_texture(ImageTexture::create_from_image(img));
			bg_image->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
			bg_image->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_COVERED);
			bg_image->set_mouse_filter(Control::MOUSE_FILTER_IGNORE);
			add_child(bg_image);
			move_child(bg_image, 1);
			kit::full_rect(bg_image);
		}
	}
	if (current && current_name == "match") {
		backdrop->set_visible(false);
		if (bg_image) bg_image->set_visible(false);
	}
}

void PMApp::show_screen(const String &name, const Dictionary &params) {
	if (current) {
		current->queue_free();
		current = nullptr;
	}
	Node *s = make_screen(name, params);
	if (!s) s = make_screen("menu", Dictionary());
	current = s;
	current_name = name;
	add_child(s);
	Control *c = Object::cast_to<Control>(s);
	if (c) kit::full_rect(c);
	bool is_match = name == "match";
	if (backdrop) {
		backdrop->set_visible(!is_match);
		if (!is_match && bd_cam) bd_cam->set_current(true);
	}
	hero_snap = (name == "menu") != hero_mode || name == "menu";
	hero_mode = name == "menu";
	if (showcase) showcase->set_visible(hero_mode || name == "title");
	if (name == "menu" && params.has("rebuild_hero")) rebuild_backdrop();
	if (bg_image) bg_image->set_visible(!is_match);
	if (sfx) sfx->crowd_on(is_match);
}

void PMApp::_process(double delta) {
	if (alive_t >= 0.0) {
		alive_t += delta;
		if (alive_t > 4.0) {
			alive_t = -1.0;
			UtilityFunctions::print("PM ready: ", RenderingServer::get_singleton()->get_current_rendering_method(), ", ", (int64_t)Time::get_singleton()->get_ticks_msec(), " ms since start, ", (int64_t)Engine::get_singleton()->get_frames_per_second(), " fps");
			if (FileAccess::file_exists(BOOT_FLAG)) DirAccess::remove_absolute(BOOT_FLAG);
		}
	}
	// keep the game smooth: if a match runs slowly, lower only the 3D resolution, step by step
	bool in_match = Object::cast_to<PMMatch>(get_current()) != nullptr;
	if (in_match && delta > 0.0 && delta < 0.5) {
		perf_t += (float)delta;
		perf_n++;
		if (perf_t > 3.f) {
			float fps = perf_n / perf_t, want = GameData::get().settings.fps == 30 ? 26.f : 46.f;
			if (fps < want && dyn_scale > 0.62f && GameData::get().settings.sharp == 0 && (OS::get_singleton()->has_feature("mobile") || OS::get_singleton()->has_feature("macos"))) {
				dyn_scale *= 0.88f;
				apply_quality();
			}
			perf_t = 0.f;
			perf_n = 0;
		}
	} else if (!in_match) {
		perf_t = -4.f; // ignore loading
		perf_n = 0;
	}
	if (!backdrop || !backdrop->is_visible() || !bd_cam) return;
	bd_t += delta * 0.05;
	stadium::follow(backdrop);
	float a = (float)bd_t;
	if (hero && showcase && showcase->is_visible()) {
		hero_t += (float)delta;
		if (hero_t > hero_next) {
			const char *acts[3] = { "Dance", "Jump", "Dance" };
			hero->play_action(acts[(int)(hero_next) % 3], 1.8f);
			hero_next = hero_t + 7.f + rng().randf() * 4.f;
		}
		Footballer::look_at = bd_cam ? bd_cam->get_position() : Vector3(0, 1.7f, 5.f);
		hero->animate((float)delta, 0.f);
	}
	if (dbg_cam) {
		bd_cam->set_fov(30);
		bd_cam->set_position(dbg_eye);
		bd_cam->look_at(dbg_look, Vector3(0, 1, 0));
		return;
	}
	if (hero_mode && hero) {
		// close-up on the club's star player: he stands on the right third of the screen
		float sway = std::sin(a * 3.f) * 0.35f;
		Vector3 eye(-2.15f + sway, 1.25f, 5.9f);
		bd_cam->set_fov(34);
		bd_cam->set_position(hero_snap ? eye : bd_cam->get_position().lerp(eye, 1.f - std::exp(-3.f * (float)delta)));
		hero_snap = false;
		bd_cam->look_at(Vector3(-1.75f + sway * 0.4f, 0.98f, 0.f), Vector3(0, 1, 0));
		return;
	}
	bd_cam->set_fov(48);
	bd_cam->set_position(Vector3(std::cos(a) * 62.f, 24.f + std::sin(a * 0.7f) * 4.f, std::sin(a) * 50.f));
	bd_cam->look_at(Vector3(0, 0, 0), Vector3(0, 1, 0));
}

void PMApp::_notification(int p_what) {
	if (p_what == NOTIFICATION_WM_CLOSE_REQUEST && FileAccess::file_exists(BOOT_FLAG)) DirAccess::remove_absolute(BOOT_FLAG);
	if (p_what == NOTIFICATION_WM_GO_BACK_REQUEST) {
		PMScreen *sc = Object::cast_to<PMScreen>(current);
		if (sc) {
			sc->on_back();
		} else if (current && current->has_method("on_back")) {
			current->call("on_back");
		} else if (current_name != "menu") {
			go("menu");
		} else {
			get_tree()->quit();
		}
	}
}

} // namespace pm
