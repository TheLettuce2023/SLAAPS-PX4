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

#include "EdfInflowSystem.hpp"

#include <gz/common/Console.hh>
#include <gz/plugin/Register.hh>
#include <gz/sim/Link.hh>
#include <gz/sim/Model.hh>
#include <gz/sim/Util.hh>
#include <gz/sim/components/ChildLinkName.hh>
#include <gz/sim/components/JointAxis.hh>
#include <gz/sim/components/JointVelocity.hh>

#include <cmath>

GZ_ADD_PLUGIN(
	custom::EdfInflowSystem,
	gz::sim::System,
	custom::EdfInflowSystem::ISystemConfigure,
	custom::EdfInflowSystem::ISystemPreUpdate)

using namespace custom;

void EdfInflowSystem::Configure(const gz::sim::Entity &entity, const std::shared_ptr<const sdf::Element> &sdf,
				gz::sim::EntityComponentManager &ecm, gz::sim::EventManager &event_manager)
{
	_model = entity;

	if (sdf->HasElement("joint_name")) { _joint_name = sdf->Get<std::string>("joint_name"); }

	if (sdf->HasElement("motor_constant")) { _motor_constant = sdf->Get<double>("motor_constant"); }

	if (sdf->HasElement("exit_area")) { _exit_area = sdf->Get<double>("exit_area"); }

	if (sdf->HasElement("air_density")) { _air_density = sdf->Get<double>("air_density"); }

	_valid = !_joint_name.empty() && _motor_constant > 0. && _exit_area > 0. && _air_density > 0.;

	if (!_valid) {
		gzerr << "EdfInflow: <joint_name>, and positive <motor_constant>, <exit_area> and <air_density> are required"
		      << std::endl;
	}
}

bool EdfInflowSystem::resolve(gz::sim::EntityComponentManager &ecm)
{
	const gz::sim::Model model(_model);
	_joint = model.JointByName(ecm, _joint_name);

	if (_joint == gz::sim::kNullEntity) { return false; }

	const auto *child = ecm.Component<gz::sim::components::ChildLinkName>(_joint);
	_rotor = child ? model.LinkByName(ecm, child->Data()) : gz::sim::kNullEntity;

	if (_rotor == gz::sim::kNullEntity) { return false; }

	if (const auto *axis = ecm.Component<gz::sim::components::JointAxis>(_joint)) {
		_axis = axis->Data().Xyz().Normalized();
	}

	gz::sim::Link(_rotor).EnableVelocityChecks(ecm, true);

	if (!ecm.Component<gz::sim::components::JointVelocity>(_joint)) {
		ecm.CreateComponent(_joint, gz::sim::components::JointVelocity());
	}

	gzmsg << "EdfInflow: joint [" << _joint_name << "], exit area " << _exit_area << " m^2" << std::endl;
	return true;
}

void EdfInflowSystem::PreUpdate(const gz::sim::UpdateInfo &info, gz::sim::EntityComponentManager &ecm)
{
	if (info.paused || !_valid) { return; }

	if (!_resolved) {
		_resolved = resolve(ecm);

		if (!_resolved) { return; }
	}

	const auto *velocity = ecm.Component<gz::sim::components::JointVelocity>(_joint);

	if (!velocity || velocity->Data().empty() || !std::isfinite(velocity->Data()[0])) { return; }

	const double speed = velocity->Data()[0];
	const double static_thrust = _motor_constant * speed * speed;

	if (static_thrust <= 0.) { return; }

	const gz::sim::Link rotor(_rotor);
	const auto pose = gz::sim::worldPose(_rotor, ecm);
	const auto linear = rotor.WorldLinearVelocity(ecm);

	if (!linear) { return; }

	const gz::math::Vector3d axis_world = pose.Rot().RotateVector(_axis);
	const double inflow = linear->Dot(axis_world); // still air: the rotor's speed along its thrust axis

	if (!(inflow > 0.)) { return; }

	const double exit_velocity = std::sqrt(static_thrust / (_air_density * _exit_area));
	const double mass_flow = _air_density * _exit_area * exit_velocity;
	const double ram_drag = std::fmin(mass_flow * inflow, static_thrust);
	rotor.AddWorldForce(ecm, -ram_drag * axis_world);
}
