#pragma once
#include <atomic>

#include <rack.hpp>

#include "dsp/Wild.hpp"

using namespace rack;

extern Plugin* pluginInstance;

namespace tapefield {

/**
 * Read a module's double-buffered UI snapshot without tearing. Modules bump
 * snapshotSeq before and after each publish; a slot can only be overwritten
 * by the second publish after a read starts, so a copy is accepted when at
 * most one sequence step happened during it.
 */
template <class M, class S>
void readSnapshot(M* m, S& out) {
	for (int attempt = 0; attempt < 4; ++attempt) {
		uint32_t s0 = m->snapshotSeq.load(std::memory_order_acquire);
		int idx = m->snapshotIndex.load(std::memory_order_acquire);
		out = m->snapshots[idx];
		std::atomic_thread_fence(std::memory_order_acquire);
		uint32_t s1 = m->snapshotSeq.load(std::memory_order_relaxed);
		if (s1 - s0 <= 1u)
			return;
	}
}

/** The Wild knob and its CV jack: the same range, default and names on every module. */
inline void configWild(Module* m, int paramId, int inputId, const std::string& description) {
	m->configParam(paramId, 0.f, 1.f, WILD_DEFAULT, "Wild", "%", 0.f, 100.f);
	m->configInput(inputId, "Wild CV (10 V = full range)");
	m->getParamQuantity(paramId)->description = description;
}

/** Knob plus CV. The engine clamps it to 0..1. */
inline float wildAmount(Module* m, int paramId, int inputId) {
	return m->params[paramId].getValue() + m->inputs[inputId].getVoltage() / 10.f;
}

/**
 * Patches and presets saved before a control existed carry no value for it.
 * Load them with the value that makes them sound as they were saved. Call
 * after Module::paramsFromJson().
 */
inline void migrateParam(Module* m, int paramId, json_t* paramsJ, float value) {
	size_t i;
	json_t* paramJ;
	json_array_foreach(paramsJ, i, paramJ) {
		json_t* idJ = json_object_get(paramJ, "id");
		if (idJ && json_integer_value(idJ) == paramId)
			return;
	}
	m->params[paramId].setValue(value);
}

/** Wild is off in files from before it existed. */
inline void migrateWild(Module* m, int paramId, json_t* paramsJ) {
	migrateParam(m, paramId, paramsJ, 0.f);
}

} // namespace tapefield
