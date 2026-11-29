# Air-start

Gives a held vehicle its starting speed when it is released. It is used by the SLAAPS world
`worlds/slaaps_launch.sdf`: a `DetachableJoint` holds the vehicle at its spawn pose until a message arrives on the
release topic, and this system then sets the vehicle's velocity once.

Put it in a model next to the `DetachableJoint` that holds the vehicle, on the same release topic:

```xml
<plugin filename="libAirStartPlugin.so" name="custom::AirStartSystem">
  <model_name>slaaps_uav_0</model_name>      <!-- the held vehicle -->
  <link_name>base_link</link_name>           <!-- its canonical link -->
  <release_topic>/slaaps/air_start/release</release_topic>
  <linear_velocity>20 0 0</linear_velocity>  <!-- m/s, in the link's own frame -->
</plugin>
```

Release with `gz topic -t /slaaps/air_start/release -m gz.msgs.Empty -p ""`. The system waits until the joint is gone,
sets the velocity for three physics steps, and then leaves the vehicle to the physics. It releases once per
simulation run.
