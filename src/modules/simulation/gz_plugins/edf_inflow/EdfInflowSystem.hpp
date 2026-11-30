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

#include <gz/math/Vector3.hh>
#include <gz/sim/System.hh>

#include <memory>
#include <string>

namespace custom
{

// Thrust loss of a ducted fan with airspeed (momentum theory). Motor models give a rotor the static thrust k * w^2 at
// any speed. In flight the fan must also accelerate the air it takes in, so the net thrust is T = mdot * (Ve - V) =
// Ts * (1 - V / Ve), with Ts = k * w^2, the exhaust velocity Ve = sqrt(Ts / (rho * Ae)) and mdot = rho * Ae * Ve.
// Each step this system applies the ram drag mdot * V against the thrust axis of the rotor link (V: the link's speed
// along that axis, still air), never more than Ts, so the net thrust never turns negative.
class EdfInflowSystem :
	public gz::sim::System,
	public gz::sim::ISystemConfigure,
	public gz::sim::ISystemPreUpdate
{
public:
	void Configure(const gz::sim::Entity &entity, const std::shared_ptr<const sdf::Element> &sdf,
		       gz::sim::EntityComponentManager &ecm, gz::sim::EventManager &event_manager) final;

	void PreUpdate(const gz::sim::UpdateInfo &info, gz::sim::EntityComponentManager &ecm) final;

private:
	bool resolve(gz::sim::EntityComponentManager &ecm);

	gz::sim::Entity _model{gz::sim::kNullEntity};
	std::string _joint_name;
	double _motor_constant{0.};
	double _exit_area{0.};
	double _air_density{1.225};

	gz::sim::Entity _joint{gz::sim::kNullEntity};
	gz::sim::Entity _rotor{gz::sim::kNullEntity};
	gz::math::Vector3d _axis{0., 0., 1.}; // thrust axis in the rotor link's frame (the joint axis)
	bool _resolved{false};
	bool _valid{false};
};

} // namespace custom
