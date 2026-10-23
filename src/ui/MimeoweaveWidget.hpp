#pragma once

#include <rack.hpp>

#include "../Mimeoweave.hpp"

namespace tapefield {

struct MimeoweaveWidget : rack::app::ModuleWidget {
	Mimeoweave* module = nullptr;

	explicit MimeoweaveWidget(Mimeoweave* module);
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
