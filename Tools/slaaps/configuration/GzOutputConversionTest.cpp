// The simulated SLAAPS servo and ESC in gz_bridge must invert the SLAAPS pulse mappings: every command SLAAPS writes
// reaches the Gazebo plant as the deflection and thrust SLAAPS meant.
#include <lib/slaaps/VehicleConfiguration.hpp>
#include <modules/simulation/gz_bridge/SlaapsGzConversion.hpp>

#include <cmath>
#include <cstdio>
#include <limits>

namespace
{
using slaaps::CanardConfiguration;
constexpr float kNan = std::numeric_limits<float>::quiet_NaN();

CanardConfiguration canard(float negative, float neutral, float positive, float deflection_max_deg,
			   float zero_offset_deg = 0.F)
{
	CanardConfiguration c{};
	c.pwm_negative = negative;
	c.pwm_neutral = neutral;
	c.pwm_positive = positive;
	c.maximum_deflection_deg = deflection_max_deg;
	c.zero_offset_deg = zero_offset_deg;
	return c;
}

double toDegrees(double radians) { return radians / slaaps_gz::kRadiansPerDegree; }

// The routed output reports the corrected pulses (ActuatorRouting); a descending calibration is a reversed channel
// whose negative end is MAX. Every normalized command, written in whole microseconds like the PWM drivers, returns
// command x SLA_Cn_DEF_MAX to within the half microsecond of rounding.
bool canardRoundTrip(const CanardConfiguration &c)
{
	const auto pulses = slaaps::correctedCanardPulses(c);
	const bool reversed = pulses.negative > pulses.positive;
	const float minimum = reversed ? pulses.positive : pulses.negative;
	const float maximum = reversed ? pulses.negative : pulses.positive;

	for (int step = -16; step <= 16; ++step) {
		const float value = static_cast<float>(step) / 16.F;
		const float pulse = std::round(slaaps::canardPulse(c, value));
		const float side = std::fabs((value < 0.F ? pulses.negative : pulses.positive) - pulses.neutral);
		const double tolerance = .5 / static_cast<double>(side) * static_cast<double>(c.maximum_deflection_deg) + 1.e-6;
		double angle{};

		if (!slaaps_gz::canardAngle(pulse, minimum, pulses.neutral, maximum, reversed, c.maximum_deflection_deg, angle)
		    || std::fabs(toDegrees(angle) - static_cast<double>(value * c.maximum_deflection_deg)) > tolerance) {
			return false;
		}
	}

	return true;
}

// Every normalized EDF command, written as ManualOutputBank writes it, gives the SLAAPS curve thrust through the Gazebo
// motor model (thrust = k w^2).
bool thrustRoundTrip(const float (&curve)[slaaps_gz::kThrustPoints], float motor_constant)
{
	slaaps::VehicleConfiguration c{};

	for (unsigned i = 0; i < slaaps_gz::kThrustPoints; ++i) { c.edf_thrust[i] = curve[i]; }

	// Synthetic, only so the SLAAPS curve check accepts the curve; the interpolation does not use them.
	c.edf_voltage = 37.F;
	c.edf_rise = 2.F;
	c.edf_fall = 3.F;

	for (int step = 0; step <= 64; ++step) {
		const float command = static_cast<float>(step) / 64.F;
		const float pulse = 1000.F + command * (2000.F - 1000.F);
		float thrust{};
		double velocity{};

		if (!slaaps::commandToThrust(c, command, thrust)
		    || !slaaps_gz::edfRotorVelocity(pulse, 1000.F, 2000.F, curve, motor_constant, velocity)
		    || std::fabs(static_cast<double>(motor_constant) * velocity * velocity - static_cast<double>(thrust))
		    > 1.e-4 * (1. + static_cast<double>(thrust))) {
			return false;
		}
	}

	return true;
}
} // namespace

bool slaapsGzOutputConversionTests(unsigned &checks)
{
	bool passed = true;
	auto expect = [&](bool condition, const char *description) {
		++checks;

		if (!condition) { std::fprintf(stderr, "FAIL gz output: %s\n", description); passed = false; }
	};

	// Canard servos.
	expect(canardRoundTrip(canard(1372.F, 1539.F, 1706.F, 15.F)), "ascending calibration returns each commanded deflection");
	expect(canardRoundTrip(canard(1706.F, 1539.F, 1372.F, 15.F)),
	       "descending calibration on a reversed channel returns each commanded deflection");
	expect(canardRoundTrip(canard(1100.F, 1500.F, 1800.F, 12.F)), "unequal travel maps each side on its own");
	expect(canardRoundTrip(canard(1333.F, 1500.F, 1667.F, 15.F, -10.F)),
	       "centre-corrected pulses return the deflection about the true zero");
	expect(canardRoundTrip(canard(1333.F, 1500.F, 1667.F, 15.F, 3.5F)), "a positive centre correction round-trips too");

	double angle{};
	expect(slaaps_gz::canardAngle(1539.F, 1372.F, 1539.F, 1706.F, false, 15.F, angle) && std::fabs(angle) < 1.e-12,
	       "CENT is zero deflection");
	expect(slaaps_gz::canardAngle(1706.F, 1372.F, 1539.F, 1706.F, false, 15.F, angle)
	       && std::fabs(toDegrees(angle) - 15.) < 1.e-9, "MAX is +DEF_MAX");
	expect(slaaps_gz::canardAngle(1372.F, 1372.F, 1539.F, 1706.F, true, 15.F, angle)
	       && std::fabs(toDegrees(angle) - 15.) < 1.e-9, "MIN is +DEF_MAX on a reversed channel");
	expect(slaaps_gz::canardAngle(2000.F, 1372.F, 1539.F, 1706.F, false, 15.F, angle)
	       && std::fabs(toDegrees(angle) - 15.) < 1.e-9
	       && slaaps_gz::canardAngle(900.F, 1372.F, 1539.F, 1706.F, false, 15.F, angle)
	       && std::fabs(toDegrees(angle) + 15.) < 1.e-9, "pulses beyond the calibrated travel stop at its ends");
	expect(!slaaps_gz::canardAngle(0.F, 1372.F, 1539.F, 1706.F, false, 15.F, angle)
	       && !slaaps_gz::canardAngle(kNan, 1372.F, 1539.F, 1706.F, false, 15.F, angle),
	       "no pulse and a non-finite pulse give no angle");
	expect(!slaaps_gz::canardAngle(1500.F, 1539.F, 1539.F, 1706.F, false, 15.F, angle)
	       && !slaaps_gz::canardAngle(1500.F, 1372.F, 1706.F, 1706.F, false, 15.F, angle),
	       "a calibration without travel on both sides gives no angle");
	expect(!slaaps_gz::canardAngle(1600.F, 1372.F, 1539.F, 1706.F, false, 0.F, angle)
	       && !slaaps_gz::canardAngle(1600.F, 1372.F, 1539.F, 1706.F, false, kNan, angle),
	       "an unconfigured deflection gives no angle");

	// EDF ESC and motor model.
	const float linear_curve[slaaps_gz::kThrustPoints] {0.F, 10.7922F, 21.5844F, 32.3767F, 43.1689F};
	const float bent_curve[slaaps_gz::kThrustPoints] {0.F, 5.F, 15.F, 30.F, 50.F};
	constexpr float k = 7.8e-5F;
	expect(thrustRoundTrip(linear_curve, k), "every EDF command gives the curve thrust through the motor model");
	expect(thrustRoundTrip(bent_curve, 1.2e-5F), "a non-linear curve is followed between its points");

	double velocity{1.};
	expect(slaaps_gz::edfRotorVelocity(0.F, 1000.F, 2000.F, linear_curve, k, velocity) && velocity <= 0.,
	       "no pulse stops the motor");
	velocity = 1.;
	expect(slaaps_gz::edfRotorVelocity(1000.F, 1000.F, 2000.F, linear_curve, k, velocity) && velocity <= 0.,
	       "the stop pulse stops the motor");
	velocity = 1.;
	expect(slaaps_gz::edfRotorVelocity(1000.F, 1000.F, 2000.F, linear_curve, 0.F, velocity) && velocity <= 0.
	       && !slaaps_gz::edfRotorVelocity(1500.F, 1000.F, 2000.F, linear_curve, 0.F, velocity) && velocity <= 0.,
	       "an unconfigured motor constant still stops the motor but cannot spin it");
	const float offset_curve[slaaps_gz::kThrustPoints] {1.F, 10.F, 20.F, 30.F, 40.F};
	const float flat_curve[slaaps_gz::kThrustPoints] {0.F, 10.F, 10.F, 30.F, 40.F};
	expect(!slaaps_gz::edfRotorVelocity(1500.F, 1000.F, 2000.F, offset_curve, k, velocity)
	       && !slaaps_gz::edfRotorVelocity(1500.F, 1000.F, 2000.F, flat_curve, k, velocity),
	       "a curve SLAAPS would reject is not used");
	expect(slaaps_gz::edfRotorVelocity(2100.F, 1000.F, 2000.F, linear_curve, k, velocity)
	       && std::fabs(static_cast<double>(k) * velocity * velocity - 43.1689) < 1.e-3,
	       "pulses beyond MAX give full thrust");
	expect(!slaaps_gz::edfRotorVelocity(kNan, 1000.F, 2000.F, linear_curve, k, velocity), "a non-finite pulse is rejected");

	return passed;
}
