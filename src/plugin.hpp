#pragma once
#include <atomic>

#include <rack.hpp>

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

} // namespace tapefield
