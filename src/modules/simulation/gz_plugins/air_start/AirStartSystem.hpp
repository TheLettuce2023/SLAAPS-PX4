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
#include <gz/msgs/empty.pb.h>
#include <gz/sim/System.hh>
#include <gz/transport/Node.hh>

#include <atomic>
#include <memory>
#include <string>

namespace custom
{
// Air-start for a vehicle held in place. A DetachableJoint holds the vehicle at its spawn pose, so PX4 sees it at rest
// while the estimator aligns and the pilot arms. A message on the release topic detaches that joint; once the joint is
// gone, this system sets the vehicle's velocity to <linear_velocity> (m/s, in the link's own frame) for a few steps and
// then leaves it to the physics.
class AirStartSystem :
	public gz::sim::System,
	public gz::sim::ISystemConfigure,
	public gz::sim::ISystemPreUpdate
{
public:
	void Configure(const gz::sim::Entity &entity, const std::shared_ptr<const sdf::Element> &sdf,
		       gz::sim::EntityComponentManager &ecm, gz::sim::EventManager &event_manager) final;

	void PreUpdate(const gz::sim::UpdateInfo &info, gz::sim::EntityComponentManager &ecm) final;

private:
	void releaseCallback(const gz::msgs::Empty &message);
	bool held(const gz::sim::EntityComponentManager &ecm) const;

	static constexpr unsigned kVelocitySteps = 3;

	gz::transport::Node _node;
	std::string _model_name;
	std::string _link_name{"base_link"};
	std::string _release_topic;
	gz::math::Vector3d _velocity{20., 0., 0.};
	std::atomic<bool> _release_requested{false};
	gz::sim::Entity _link{gz::sim::kNullEntity};
	unsigned _steps_left{0};
	bool _releasing{false};
	bool _done{false};
};
} // namespace custom
