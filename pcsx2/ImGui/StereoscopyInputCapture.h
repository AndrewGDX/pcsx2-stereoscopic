// SPDX-License-Identifier: GPL-3.0+
#pragma once

#include <array>
#include <cstddef>

// Frontends that submit pad state directly must also suppress held guest buttons
// after an overlay closes. InputManager handles this for its own event sources.
class StereoscopyInputCapture
{
public:
	struct Result
	{
		bool began;
		bool consume;
	};

	bool SetOpen(bool open)
	{
		const bool began = open && !m_captured;
		if (began)
		{
			for (std::size_t p = 0; p < m_held.size(); p++)
				for (std::size_t k = 0; k < m_held[p].size(); k++)
					m_suppressed[p][k] = m_suppressed[p][k] || m_held[p][k];
		}
		m_captured = open;
		return began;
	}

	Result Observe(std::size_t port, std::size_t key, float value, bool digital, bool was_open, bool open)
	{
		if (port >= m_held.size() || key >= m_held[0].size())
			return {false, true};
		const bool began = SetOpen(open);
		m_held[port][key] = value > 0.0f;
		if (was_open || open)
		{
			m_suppressed[port][key] = digital && value > 0.0f;
			return {began, true};
		}
		if (value == 0.0f || !digital)
			m_suppressed[port][key] = false;
		return {began, m_suppressed[port][key]};
	}

	void Reset() { *this = {}; }

private:
	std::array<std::array<bool, 256>, 8> m_held{};
	std::array<std::array<bool, 256>, 8> m_suppressed{};
	bool m_captured = false;
};
