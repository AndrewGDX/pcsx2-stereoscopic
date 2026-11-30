// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <cstdint>

namespace MetaStereoPolicy
{
	// Protected by the integration's mutex. Surface callbacks and queued GS work
	// can arrive after another mode change or Activity recreation.
	struct Composition
	{
		uint64_t generation = 0;
		bool desired = false;
		bool composed = false;
		bool pending = false;
		bool quiesced = false;

		uint64_t Begin()
		{
			pending = true;
			quiesced = false;
			return ++generation;
		}
		bool Quiesce(uint64_t request)
		{
			if (!pending || request != generation)
				return false;
			quiesced = true;
			return true;
		}
		bool Commit(uint64_t request, bool stereo)
		{
			if (request != generation || !pending || !quiesced || stereo != desired)
				return false;
			composed = stereo;
			pending = false;
			return true;
		}
		void DestroySurface()
		{
			++generation;
			composed = pending = quiesced = false;
		}
		bool CanPresent(bool windowed = false, bool surface = false) const
		{
			return (!windowed || surface) && !pending && desired == composed;
		}
		bool Ready() const { return desired && CanPresent(); }
	};
} // namespace MetaStereoPolicy
