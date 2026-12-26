#pragma once
#include "util.h"

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/input_event.hpp>

#include <vector>

namespace pm {

// Menu control without a mouse: arrows / d-pad / stick move a frame between the buttons of the current
// screen, Enter / A presses, Esc / B goes back. Also draws the FPS counter.
class PMNav : public godot::Control {
	GDCLASS(PMNav, godot::Control)
	uint64_t sel_id = 0;
	bool active = false;
	float repeat_t = 0.f;
	int held = -1;
	float fps_t = 0.f, fps_show = 0.f;
	int fps_n = 0;
	float worst = 0.f;

	godot::Control *nav_root() const;
	void collect(godot::Node *n, std::vector<godot::Control *> &out) const;
	godot::Control *selected() const;
	void move(int dir); // 0 up 1 down 2 left 3 right
	void activate();
	void back();

protected:
	static void _bind_methods() {}

public:
	void _ready() override;
	void _process(double delta) override;
	void _input(const godot::Ref<godot::InputEvent> &e) override;
	void _draw() override;
};

} // namespace pm
