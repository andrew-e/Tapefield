#pragma once

#include <rack.hpp>

#include "../Spectraweave.hpp"

namespace tapefield {

struct SpectraweaveWidget : rack::app::ModuleWidget {
	Spectraweave* module = nullptr;
	int dirtyCounter = 0;

	explicit SpectraweaveWidget(Spectraweave* module);
	void step() override;
	void appendContextMenu(rack::ui::Menu* menu) override;
};

} // namespace tapefield
