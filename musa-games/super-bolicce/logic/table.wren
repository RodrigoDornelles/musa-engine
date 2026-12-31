import "config/tuning" for Tuning
import "models/pin" for Pin

class Table {
  construct new() {
    _world = Physics.new({"gravity": Tuning.gravity, "fixedStep": Tuning.fixedStep, "iterations": Tuning.iterations})
    _kinds = {}
    still_("floor", [1.054, 0.2, 19.456], [0, -0.1, 9.428], Tuning.laneFriction, Tuning.laneRestitution)
    for (side in [-1, 1]) {
      still_("gutter", [0.235, 0.2, 19.456], [side * 0.6445, -0.16, 9.428], 0.1, 0.1)
      still_("wall", [0.05, 2.65, 5.9], [side * 0.787, 1.175, 16.95], 0.3, 0.4)
    }
    pit_()
    _pins = []
    for (spot in Pin.spots) {
      var pin = _world.body({"shape": "cylinder", "radius": Tuning.pinRadius, "height": Tuning.pinHeight, "mass": Tuning.pinMass,
        "position": standing_(spot.x, spot.z), "friction": Tuning.pinFriction, "restitution": Tuning.pinRestitution,
        "linearDamping": Tuning.pinLinearDamping, "angularDamping": Tuning.pinAngularDamping, "category": 4, "mask": 7})
      _kinds[pin.id] = "pin"
      _pins.add(pin)
      pin.sleep()
    }
    _ball = _world.body({"shape": "sphere", "radius": Tuning.ballRadius, "mass": Tuning.ballMass, "position": [0, Tuning.ballRadius, 0],
      "friction": Tuning.ballFriction, "restitution": Tuning.ballRestitution, "linearDamping": Tuning.ballLinearDamping,
      "angularDamping": Tuning.ballAngularDamping, "category": 2, "mask": 5})
    _kinds[_ball.id] = "ball"
    _ball.sleep()
  }

  world { _world }
  ball { _ball }
  pins { _pins }
  kind(body) { _kinds[body.id] }

  still_(kind, size, position, friction, restitution) {
    var body = _world.body({"type": "static", "shape": "box", "size": size, "position": position, "friction": friction,
      "restitution": restitution, "category": 1})
    _kinds[body.id] = kind
  }

  pit_() {
    var floor = -Tuning.pitDepth
    var end = Tuning.pitEnd
    var middle = (Tuning.laneEnd + end) / 2
    still_("pit", [1.63, 0.2, end - Tuning.laneEnd + 0.2], [0, floor - 0.1, middle], 0.8, 0)
    still_("wall", [1.63, 1.6 - floor, 0.1], [0, (1.6 + floor) / 2, end + 0.05], 0.8, 0.05)
    still_("wall", [1.63, -0.2 - floor, 0.1], [0, (floor - 0.2) / 2, Tuning.laneEnd - 0.05], 0.8, 0.05)
    for (side in [-1, 1]) still_("wall", [0.05, -0.15 - floor, end - Tuning.laneEnd], [side * 0.787, (floor - 0.15) / 2, middle], 0.3, 0.1)
  }

  standing_(x, z) { [x, Tuning.pinHeight / 2 + 0.001, z] }

  place_(body, position, mask) {
    body.setPosition(position)
    body.setRotation([0, 0, 0])
    body.setVelocity([0, 0, 0])
    body.setAngularVelocity([0, 0, 0])
    body.mask = mask
    body.sleep()
  }

  rack() {
    var spots = Pin.spots
    for (i in 0..._pins.count) place_(_pins[i], standing_(spots[i].x, spots[i].z), 7)
  }

  keep(standing) {
    for (i in 0..._pins.count) {
      var pin = _pins[i]
      var p = pin.position
      if (standing[i]) {
        place_(pin, standing_(p.x, p.z), 7)
      } else {
        place_(pin, [0, -5, 0], 0)
      }
    }
  }

  hold(lat) { place_(_ball, [-lat, Tuning.ballRadius, 0], 5) }

  park() { place_(_ball, [0, -5, 2], 0) }

  launch(lat, angle, force) {
    var a = Math.radians(angle)
    var x = -Math.sin(a) * force
    var z = Math.cos(a) * force
    var r = Tuning.ballRadius
    hold(lat)
    _ball.wake()
    _ball.setVelocity([x, 0, z])
    _ball.setAngularVelocity([z / r, 0, -x / r])
  }

  curve(spin, dt) {
    var z = _ball.position.z
    if (spin != 0 && z >= Tuning.spinStart && z <= Tuning.laneEnd) _ball.applyImpulse([-spin * Tuning.spinPush * Tuning.ballMass * dt, 0, 0])
  }

  dropIntoGutter(side) {
    _ball.mask = 1
    rideGutter(side)
  }

  rideGutter(side) {
    var p = _ball.position
    var v = _ball.velocity
    var w = _ball.angularVelocity
    if (p.z >= Tuning.laneEnd) return
    _ball.setPosition([side * Tuning.gutterCenter, p.y, p.z])
    _ball.setVelocity([0, v.y, v.z])
    _ball.setAngularVelocity([w.x, 0, 0])
  }

  curtain() {
    var v = _ball.velocity
    if (_ball.position.z > Tuning.laneEnd && v.z > Tuning.pitSpeed) _ball.setVelocity([v.x, v.y, Tuning.pitSpeed])
  }

  offDeck_(p) { p.x.abs > Tuning.laneHalf || p.z > Tuning.laneEnd || p.z < 17.6 }

  fallen(i) {
    var pin = _pins[i]
    var p = pin.position
    return pin.up.y < 0.707 || p.y < 0.12 || offDeck_(p)
  }

  cleared_(standing) {
    for (i in 0..._pins.count) {
      if (standing[i] && !fallen(i)) return false
    }
    return true
  }

  quiet(standing) {
    if (cleared_(standing)) return true
    for (i in 0..._pins.count) {
      var pin = _pins[i]
      if (!standing[i] || offDeck_(pin.position)) continue
      if (pin.velocity.length >= 0.05 || pin.angularVelocity.length >= 0.3) return false
    }
    return true
  }
}
