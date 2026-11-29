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

#include "GZMixingInterfaceSlaaps.hpp"

#include <px4_platform_common/defines.h>
#include <px4_platform_common/log.h>

#include <cinttypes>
#include <cmath>
#include <cstdio>

namespace
{
// Output timer group of each channel, as on the board: PX4IO (boards/px4/io-v2/src/timer_config.cpp) for PWM_MAIN and
// the 6X FMU (boards/px4/fmu-v6x/src/timer_config.cpp) for PWM_AUX. Each group has one PWM_<bank>_TIM<group> setting.
constexpr uint8_t kMainTimers[] {0, 0, 1, 1, 2, 2, 2, 2};
constexpr uint8_t kAuxTimers[] {0, 0, 0, 0, 1, 1, 2, 2, 3};
constexpr unsigned kMainChannels = sizeof(kMainTimers);
constexpr unsigned kAuxChannels = sizeof(kAuxTimers);
}

bool GZSlaapsActuators::init(gz::transport::Node &node, const std::string &model_name)
{
	for (unsigned canard = 0; canard < kCanards; ++canard) {
		const std::string topic = "/model/" + model_name + "/servo_" + std::to_string(canard);
		_canard_pub[canard] = node.Advertise<gz::msgs::Double>(topic);

		if (!_canard_pub[canard].Valid()) {
			PX4_ERR("failed to advertise %s", topic.c_str());
			return false;
		}
	}

	const std::string edf_topic = "/" + model_name + "/command/motor_speed";
	_edf_pub = node.Advertise<gz::msgs::Actuators>(edf_topic);

	if (!_edf_pub.Valid()) {
		PX4_ERR("failed to advertise %s", edf_topic.c_str());
		return false;
	}

	return true;
}

bool GZSlaapsActuators::valid() const
{
	for (const auto &publisher : _canard_pub) {
		if (!publisher.Valid()) { return false; }
	}

	return _edf_pub.Valid();
}

bool GZSlaapsActuators::publishCanard(unsigned canard, double angle_rad)
{
	if (canard >= kCanards) { return false; }

	gz::msgs::Double message;
	message.set_data(angle_rad);

	if (!_canard_pub[canard].Publish(message)) { return false; }

	_canard_angle[canard] = angle_rad;
	_canard_commanded[canard] = true;
	return true;
}

bool GZSlaapsActuators::publishEdf(double velocity)
{
	gz::msgs::Actuators message;
	message.add_velocity(velocity);

	if (!_edf_pub.Publish(message)) { return false; }

	_edf_velocity = velocity;
	_edf_commanded = true;
	return true;
}

void GZSlaapsActuators::printStatus() const
{
	PX4_INFO_RAW("SLAAPS plant, last published commands:\n");

	for (unsigned canard = 0; canard < kCanards; ++canard) {
		if (_canard_commanded[canard]) {
			PX4_INFO_RAW("  canard %u (servo_%u): %.2f deg\n", canard + 1, canard,
				     _canard_angle[canard] / slaaps_gz::kRadiansPerDegree);

		} else {
			PX4_INFO_RAW("  canard %u (servo_%u): none\n", canard + 1, canard);
		}
	}

	if (_edf_commanded) {
		PX4_INFO_RAW("  EDF (motor 0): %.1f rad/s\n", _edf_velocity);

	} else {
		PX4_INFO_RAW("  EDF (motor 0): none\n");
	}
}

GZMixingInterfaceSlaaps::GZMixingInterfaceSlaaps(GZSlaapsActuators &actuators, Bank bank) :
	OutputModuleInterface(bank == Bank::Main ? MODULE_NAME "-slaaps-main" : MODULE_NAME "-slaaps-aux",
			      px4::wq_configurations::rate_ctrl),
	_actuators(actuators),
	_bank(bank),
	_channel_count(bank == Bank::Main ? kMainChannels : kAuxChannels),
	_mixing_output{bank == Bank::Main ? "PWM_MAIN" : "PWM_AUX", static_cast<uint8_t>(_channel_count), *this,
		       MixingOutput::SchedulingPolicy::Auto, false, false}
{
}

bool GZMixingInterfaceSlaaps::init()
{
	readTimerRates();
	_initialized = _actuators.valid();

	if (!_initialized) { return false; }

	ScheduleNow();
	return true;
}

void GZMixingInterfaceSlaaps::stop()
{
	_mixing_output.unregister();
	ScheduleClear();
}

void GZMixingInterfaceSlaaps::readTimerRates()
{
	// Read once, like the board's drivers: the timer settings need a reboot.
	const uint8_t *timers = _bank == Bank::Main ? kMainTimers : kAuxTimers;
	_hardware_mask = 0;

	for (unsigned channel = 0; channel < _channel_count; ++channel) {
		char name[17];
		snprintf(name, sizeof(name), "%s_TIM%u", _mixing_output.paramPrefix(), static_cast<unsigned>(timers[channel]));
		const param_t handle = param_find(name);
		int32_t setting = 0;

		if (handle == PARAM_INVALID || param_get(handle, &setting) != PX4_OK) { setting = 0; }

		// As pwm_out: a PWM rate drives the channel at that rate and OneShot (-1) drives it with no rate. Anything else
		// (unused, or DShot, which the PWM driver leaves to the DShot driver) leaves the channel undriven.
		if (setting > 0 || setting == -1) { _hardware_mask |= 1U << channel; }

		_rates[channel] = setting > 0 ? static_cast<uint16_t>(setting < UINT16_MAX ? setting : UINT16_MAX) : 0;
	}
}

void GZMixingInterfaceSlaaps::Run()
{
	_mixing_output.update();

	// Report the bank's channels, rates and calibration as the board's drivers do. The report grants nothing: SLAAPS
	// checks it against its configuration before it prepares or commands the bank.
	if (_mixing_output.slaapsInventoryDue()) {
		_mixing_output.reportSlaapsInventory(_channel_count, _hardware_mask, _rates, _initialized && _actuators.valid());
	}

	_mixing_output.updateSubscriptions(false);
}

bool GZMixingInterfaceSlaaps::updateOutputs(float outputs[MAX_ACTUATORS], unsigned num_outputs,
		unsigned num_control_groups_updated)
{
	++_writes;

	if (!_initialized) { return false; }

	bool handled = true;
	const unsigned first_canard = static_cast<unsigned>(OutputFunction::SLAAPS_Canard1);

	for (unsigned channel = 0; channel < num_outputs && channel < _channel_count; ++channel) {
		// As on the board's PWM drivers, a channel this write does not carry gets no pulse. An invalid value is not
		// handled; it also becomes no pulse, so a canard holds and the EDF stops.
		float pulse_us = 0.f;

		if (_mixing_output.isFunctionSet(channel)) {
			if (std::isfinite(outputs[channel]) && outputs[channel] >= 0.f) {
				pulse_us = roundf(outputs[channel]); // the drivers write whole microseconds

			} else {
				handled = false;
			}
		}

		const unsigned function = static_cast<unsigned>(_mixing_output.outputFunction(channel));

		if (function >= first_canard && function < first_canard + GZSlaapsActuators::kCanards) {
			handled &= writeCanard(channel, function - first_canard, pulse_us);

		} else if (function == static_cast<unsigned>(OutputFunction::SLAAPS_EDF)) {
			handled &= writeEdf(channel, pulse_us);
		}
	}

	if (handled) { ++_handled; }

	return handled;
}

bool GZMixingInterfaceSlaaps::writeCanard(unsigned channel, unsigned canard, float pulse_us)
{
	// No pulse: the servo holds its position.
	if (pulse_us <= 0.f) { return true; }

	const float deflection_max_deg[GZSlaapsActuators::kCanards] {
		_param_c1_deflection_max.get(), _param_c2_deflection_max.get(), _param_c3_deflection_max.get(),
		_param_c4_deflection_max.get()
	};
	double angle_rad{};

	return slaaps_gz::canardAngle(pulse_us, _mixing_output.minValue(channel), _mixing_output.centerValue(channel),
				      _mixing_output.maxValue(channel), _mixing_output.reversedOutputs() & (1U << channel),
				      deflection_max_deg[canard], angle_rad)
	       && _actuators.publishCanard(canard, angle_rad);
}

bool GZMixingInterfaceSlaaps::writeEdf(unsigned channel, float pulse_us)
{
	const float thrust_n[slaaps_gz::kThrustPoints] {
		_param_edf_t0.get(), _param_edf_t1.get(), _param_edf_t2.get(), _param_edf_t3.get(), _param_edf_t4.get()
	};
	double velocity{};
	const bool converted = slaaps_gz::edfRotorVelocity(pulse_us, _mixing_output.minValue(channel),
			       _mixing_output.maxValue(channel), thrust_n, _param_edf_motor_constant.get(), velocity);

	if (!converted && !_edf_fault_reported) {
		PX4_ERR("SLAAPS EDF: no thrust for %.0f us; check SIM_GZ_SL_EDF_K and SLA_EDF_T0..T4", (double)pulse_us);
		_edf_fault_reported = true;
	}

	// Fail closed: without a thrust the motor stops and the write is not handled, so SLAAPS never acknowledges it.
	return _actuators.publishEdf(converted ? velocity : 0.) && converted;
}

void GZMixingInterfaceSlaaps::printStatus() const
{
	_mixing_output.printStatus();
	PX4_INFO_RAW("writes: %" PRIu32 ", handled: %" PRIu32 ", channels: %u, driven mask: 0x%03" PRIx32 "\n",
		     _writes, _handled, _channel_count, _hardware_mask);
}
