import "tuning" for Tuning
import "phisics/wind" for Weather

class Plane is Actor {
  construct new(startX, weather) {
    super()
    _weather = weather
    position = Vec3.new(startX, Tuning.startHeight, 0)
    _speed = Tuning.cruiseSpeed
    _crashes = 0
    _stun = 0
  }

  speed { _speed }
  crashes { _crashes }
  distance { position.z }

  steer(player, dt) {
    var turn = Input.axis(player, Axis.leftX)
    if (Input.held(player, Button.right)) turn = turn + 1
    if (Input.held(player, Button.left)) turn = turn - 1
    var lift = -Input.axis(player, Axis.leftY)
    if (Input.held(player, Button.up)) lift = lift + 1
    if (Input.held(player, Button.down)) lift = lift - 1
    fly(turn, lift, Input.held(player, Button.a), dt)
  }

  fly(turn, lift, boost, dt) {
    turn = Math.clamp(turn, -1, 1)
    lift = Math.clamp(lift, -1, 1)

    var breeze = _weather.at(position)
    var roll = Math.lerp(rotation.z, turn * Tuning.maxBank, Math.min(1, Tuning.bankRate * dt)) - breeze.x * Tuning.windRoll * dt
    var pitch = -rotation.x + lift * Tuning.pitchRate * dt
    if (lift == 0) pitch = pitch * (1 - Math.min(1, Tuning.levelRate * dt))
    pitch = Math.clamp(pitch + breeze.y * Tuning.windLift * dt, -Tuning.maxPitch, Tuning.maxPitch)
    var yaw = -roll * Tuning.yawFollow

    var target = Tuning.cruiseSpeed - Math.sin(pitch) * 6
    if (boost) target = target + Tuning.boost
    _speed = Math.lerp(_speed, target, Math.min(1, 1.5 * dt))

    var velocity = Vec3.new(-Math.sin(roll) * _speed * Tuning.bankDrift, Math.sin(pitch) * _speed, Math.cos(pitch) * _speed)
    var moved = position + (velocity + breeze * Tuning.windCarry) * dt
    moved.y = Math.clamp(moved.y, Tuning.floor, Tuning.ceiling)

    _stun = Math.max(0, _stun - dt)
    var hit = Collision.hit(moved, Tuning.bodyRadius, Layer.a)
    if (hit != null) {
      moved = moved + hit.push
      if (_stun == 0) {
        _crashes = _crashes + 1
        _speed = Math.max(Tuning.minSpeed, _speed * Tuning.crashSlowdown)
        _stun = Tuning.stunTime
      }
    }

    position = moved
    rotation = Vec3.new(-pitch, yaw, roll)
  }

  save() { [position, rotation, _speed, _crashes, _stun] }

  load(state) {
    position = state[0]
    rotation = state[1]
    _speed = state[2]
    _crashes = state[3]
    _stun = state[4]
  }
}
