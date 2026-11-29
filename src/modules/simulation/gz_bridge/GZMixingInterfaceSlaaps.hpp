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

#include "SlaapsGzConversion.hpp"

#include <lib/mixer_module/mixer_module.hpp>
#include <px4_platform_common/module_params.h>

#include <gz/msgs/actuators.pb.h>
#include <gz/msgs/double.pb.h>
#include <gz/transport.hh>

#include <string>

// The simulated SLAAPS servos and EDF ESC. Both banks publish through this one set, because a canard or the EDF may be
// routed to either bank and a gz-transport node cannot advertise the same topic twice. The topics are the stock gz
// output topics: canard n is joint servo_<n-1> and the EDF is motor 0.
class GZSlaapsActuators
{
public:
	static constexpr unsigned kCanards = 4;

	bool init(gz::transport::Node &node, const std::string &model_name);
	bool valid() const;
	bool publishCanard(unsigned canard, double angle_rad);
	bool publishEdf(double velocity);
	void printStatus() const;

private:
	gz::transport::Node::Publisher _canard_pub[kCanards] {};
	gz::transport::Node::Publisher _edf_pub{};
	double _canard_angle[kCanards] {};
	double _edf_velocity{};
	bool _canard_commanded[kCanards] {};
	bool _edf_commanded{};
};

// One SLAAPS output bank: PWM_MAIN (PX4IO on the board) or PWM_AUX (pwm_out on the 6X FMU). It owns the bank's
// MixingOutput and reports its channels to SLAAPS as the board's PWM drivers do, so preparation, commands, handled
// acknowledgements and recovery all take the real path. Its pulses drive the simulated servos and ESC.
class GZMixingInterfaceSlaaps : public OutputModuleInterface
{
public:
	enum class Bank : uint8_t { Main, Aux };

	GZMixingInterfaceSlaaps(GZSlaapsActuators &actuators, Bank bank);

	bool init();
	void stop();
	void printStatus() const;

	bool updateOutputs(float outputs[MAX_ACTUATORS], unsigned num_outputs, unsigned num_control_groups_updated) override;

private:
	friend class GZBridge;

	void Run() override;

	void readTimerRates();
	bool writeCanard(unsigned channel, unsigned canard, float pulse_us);
	bool writeEdf(unsigned channel, float pulse_us);

	GZSlaapsActuators &_actuators;
	const Bank _bank;
	const unsigned _channel_count;
	MixingOutput _mixing_output;

	uint32_t _hardware_mask{0};
	uint16_t _rates[16] {};
	bool _initialized{false};
	bool _edf_fault_reported{false};
	uint32_t _writes{0};
	uint32_t _handled{0};

	DEFINE_PARAMETERS(
		(ParamFloat<px4::params::SIM_GZ_SL_EDF_K>) _param_edf_motor_constant,
		(ParamFloat<px4::params::SLA_C1_DEF_MAX>) _param_c1_deflection_max,
		(ParamFloat<px4::params::SLA_C2_DEF_MAX>) _param_c2_deflection_max,
		(ParamFloat<px4::params::SLA_C3_DEF_MAX>) _param_c3_deflection_max,
		(ParamFloat<px4::params::SLA_C4_DEF_MAX>) _param_c4_deflection_max,
		(ParamFloat<px4::params::SLA_EDF_T0>) _param_edf_t0,
		(ParamFloat<px4::params::SLA_EDF_T1>) _param_edf_t1,
		(ParamFloat<px4::params::SLA_EDF_T2>) _param_edf_t2,
		(ParamFloat<px4::params::SLA_EDF_T3>) _param_edf_t3,
		(ParamFloat<px4::params::SLA_EDF_T4>) _param_edf_t4
	)
};
