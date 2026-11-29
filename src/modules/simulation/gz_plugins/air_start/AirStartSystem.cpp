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

#include "AirStartSystem.hpp"

#include <gz/common/Console.hh>
#include <gz/plugin/Register.hh>
#include <gz/sim/Link.hh>
#include <gz/sim/Model.hh>
#include <gz/sim/components/AngularVelocityCmd.hh>
#include <gz/sim/components/DetachableJoint.hh>
#include <gz/sim/components/LinearVelocityCmd.hh>
#include <gz/sim/components/Model.hh>
#include <gz/sim/components/Name.hh>

using namespace custom;

GZ_ADD_PLUGIN(
	AirStartSystem,
	gz::sim::System,
	AirStartSystem::ISystemConfigure,
	AirStartSystem::ISystemPreUpdate
)

void AirStartSystem::Configure(const gz::sim::Entity &entity, const std::shared_ptr<const sdf::Element> &sdf,
			       gz::sim::EntityComponentManager &ecm, gz::sim::EventManager &event_manager)
{
	_model_name = sdf->Get<std::string>("model_name", "").first;
	_link_name = sdf->Get<std::string>("link_name", _link_name).first;
	_release_topic = sdf->Get<std::string>("release_topic", "").first;
	_velocity = sdf->Get<gz::math::Vector3d>("linear_velocity", _velocity).first;

	if (_model_name.empty() || _release_topic.empty()) {
		gzerr << "AirStart needs <model_name> and <release_topic>" << std::endl;
		return;
	}

	if (!_node.Subscribe(_release_topic, &AirStartSystem::releaseCallback, this)) {
		gzerr << "AirStart failed to subscribe to " << _release_topic << std::endl;
		return;
	}

	gzmsg << "AirStart: " << _model_name << " leaves at " << _velocity << " m/s (body frame) on " << _release_topic
	      << std::endl;
}

void AirStartSystem::releaseCallback(const gz::msgs::Empty &message)
{
	_release_requested = true;
}

bool AirStartSystem::held(const gz::sim::EntityComponentManager &ecm) const
{
	bool joint_found = false;

	ecm.Each<gz::sim::components::DetachableJoint>([&](const gz::sim::Entity &,
	const gz::sim::components::DetachableJoint * joint) {
		joint_found = joint->Data().childLink == _link;
		return !joint_found;
	});

	return joint_found;
}

void AirStartSystem::PreUpdate(const gz::sim::UpdateInfo &info, gz::sim::EntityComponentManager &ecm)
{
	if (info.paused || _done) {
		return;
	}

	if (!_releasing) {
		if (!_release_requested) {
			return;
		}

		const gz::sim::Entity model = ecm.EntityByComponents(gz::sim::components::Model(),
					      gz::sim::components::Name(_model_name));
		_link = model == gz::sim::kNullEntity ? gz::sim::kNullEntity : gz::sim::Model(model).LinkByName(ecm, _link_name);

		if (_link == gz::sim::kNullEntity) {
			gzerr << "AirStart: no link " << _link_name << " in model " << _model_name << std::endl;
			_release_requested = false;
			return;
		}

		_releasing = true;
		_steps_left = kVelocitySteps;
	}

	// The DetachableJoint system drops its joint on the same topic. A velocity set while the joint still holds the
	// vehicle would act against the joint, so wait until the joint is gone.
	if (held(ecm)) {
		return;
	}

	const gz::sim::Link link(_link);

	if (_steps_left > 0) {
		link.SetLinearVelocity(ecm, _velocity);
		link.SetAngularVelocity(ecm, gz::math::Vector3d::Zero);

		if (--_steps_left == 0) {
			gzmsg << "AirStart: released " << _model_name << std::endl;
		}

		return;
	}

	// From here on the physics alone moves the vehicle.
	ecm.RemoveComponent<gz::sim::components::LinearVelocityCmd>(_link);
	ecm.RemoveComponent<gz::sim::components::AngularVelocityCmd>(_link);
	_done = true;
}
