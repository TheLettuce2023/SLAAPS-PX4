/****************************************************************************
 *
 *   Copyright (c) 2026 PX4 Development Team. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in
 *    the documentation and/or other materials provided with the
 *    distribution.
 * 3. Neither the name PX4 nor the names of its contributors may be
 *    used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
 * FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
 * COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
 * BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS
 * OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
 * AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 *
 ****************************************************************************/

#pragma once

#include <cmath>

// Simulated servo and ESC responses of the SLAAPS output banks in gz_bridge. They invert the SLAAPS pulse mappings
// (canardPulse() and the EDF pulse in ManualOutputBank), so the Gazebo plant receives the deflection and thrust that
// SLAAPS commanded. They use no PX4 types, so the host tests can check them without Gazebo.
namespace slaaps_gz
{

constexpr unsigned kThrustPoints = 5; // SLA_EDF_T0..T4: thrust at normalized command 0, .25, .5, .75 and 1
constexpr double kRadiansPerDegree = 3.14159265358979323846 / 180.;

// A canard servo. The channel's CENT pulse is zero deflection. The pulse at the negative end (MIN, or MAX on a reversed
// channel) is -deflection_max and the other end is +deflection_max, linear on each side. Beyond its calibrated travel
// the servo stops at the end. The caller handles a pulse of zero (no pulse), which commands no angle.
inline bool canardAngle(float pulse_us, float minimum_us, float center_us, float maximum_us, bool reversed,
			float deflection_max_deg, double &angle_rad)
{
	if (!std::isfinite(pulse_us) || !(pulse_us > 0.f) || !(minimum_us < center_us) || !(center_us < maximum_us)
	    || !std::isfinite(deflection_max_deg) || !(deflection_max_deg > 0.f)) {
		return false;
	}

	const float negative = reversed ? maximum_us : minimum_us;
	const float positive = reversed ? minimum_us : maximum_us;
	const float offset = pulse_us - center_us;
	float value = offset * (positive - center_us) >= 0.f ? offset / (positive - center_us) : -offset / (negative - center_us);
	value = value < -1.f ? -1.f : (value > 1.f ? 1.f : value);
	angle_rad = static_cast<double>(value) * static_cast<double>(deflection_max_deg) * kRadiansPerDegree;
	return true;
}

// The curve part of the SLAAPS thrust curve check: no thrust at zero command, then finite and strictly increasing.
inline bool validThrustCurve(const float thrust_n[kThrustPoints])
{
	if (!(thrust_n[0] >= 0.f && thrust_n[0] <= 0.f)) { return false; }

	for (unsigned i = 1; i < kThrustPoints; ++i) {
		if (!std::isfinite(thrust_n[i]) || !(thrust_n[i] > thrust_n[i - 1])) { return false; }
	}

	return true;
}

// The EDF ESC, calibrated MIN..MAX. With no pulse, or a pulse at or below MIN, the motor stops. Above MIN the normalized
// command (pulse - MIN) / (MAX - MIN) gives the thrust from the SLA_EDF_T curve, interpolated as SLAAPS does. The
// Gazebo motor model makes thrust = k * w^2, so the rotor velocity command is w = sqrt(thrust / k).
inline bool edfRotorVelocity(float pulse_us, float minimum_us, float maximum_us, const float thrust_n[kThrustPoints],
			     float motor_constant, double &velocity)
{
	velocity = 0.;

	if (!std::isfinite(pulse_us) || !std::isfinite(minimum_us)) { return false; }

	if (pulse_us <= minimum_us) { return true; }

	if (!std::isfinite(maximum_us) || !(minimum_us < maximum_us) || !validThrustCurve(thrust_n)
	    || !std::isfinite(motor_constant) || !(motor_constant > 0.f)) {
		return false;
	}

	const float command = pulse_us >= maximum_us ? 1.f : (pulse_us - minimum_us) / (maximum_us - minimum_us);
	const float coordinate = command * static_cast<float>(kThrustPoints - 1);
	const unsigned low = static_cast<unsigned>(coordinate);
	const float thrust = low >= kThrustPoints - 1 ? thrust_n[kThrustPoints - 1]
			     : thrust_n[low] + (coordinate - static_cast<float>(low)) * (thrust_n[low + 1] - thrust_n[low]);
	velocity = std::sqrt(static_cast<double>(thrust) / static_cast<double>(motor_constant));
	return std::isfinite(velocity);
}

} // namespace slaaps_gz
