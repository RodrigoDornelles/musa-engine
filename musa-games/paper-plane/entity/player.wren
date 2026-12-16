import "config/tuning" for Tuning
import "physics/wind" for Weather

var Vertices = [Vec3.new(0, 0, 1.4), Vec3.new(-0.9, 0.05, -0.8), Vec3.new(0.9, 0.05, -0.8), Vec3.new(0, -0.18, -0.8), Vec3.new(0, 0, -0.6)]
var Indices = [0, 1, 4, 0, 4, 2, 0, 3, 4]
var WhitePaper = Model.mesh(Vertices, Indices, Vec4.new(0.97, 0.97, 0.92, 1))
var RedPaper = Model.mesh(Vertices, Indices, Vec4.new(0.95, 0.45, 0.4, 1))
WhitePaper.facet()
RedPaper.facet()

class Player is Actor {
  construct new(startX, weather, model) {
    super()
    _model = model
    scale = Vec3.new(Tuning.planeScale, Tuning.planeScale, Tuning.planeScale)
    _weather = weather
    _startX = startX
    position = Vec3.new(startX, Tuning.startHeight, 0)
    _speed = Tuning.cruiseSpeed
    _crashes = 0
    _stun = 0
    _drift = 0
  }

  model { _model }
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
    var roll = Math.lerp(rotation.z, turn * Tuning.maxBank, Math.min(1, (turn == 0 ? Tuning.bankReturn : Tuning.bankRate) * dt)) - breeze.x * Tuning.windRoll * dt
    var pitch = -rotation.x + lift * Tuning.pitchRate * dt
    if (lift == 0) pitch = pitch * (1 - Math.min(1, Tuning.levelRate * dt))
    pitch = Math.clamp(pitch + breeze.y * Tuning.windLift * dt, -Tuning.maxPitch, Tuning.maxPitch)
    var yaw = -roll * Tuning.yawFollow

    var target = Tuning.cruiseSpeed - Math.sin(pitch) * 6
    if (boost) target = target + Tuning.boost
    _speed = Math.lerp(_speed, target, Math.min(1, 1.5 * dt))

    _drift = Math.lerp(_drift, -Math.sin(roll) * _speed * Tuning.bankDrift, Math.min(1, Tuning.driftInertia * dt))
    var velocity = Vec3.new(_drift, Math.sin(pitch) * _speed, Math.cos(pitch) * _speed)
    var moved = position + (velocity + breeze * Tuning.windCarry) * dt
    moved.y = Math.clamp(moved.y, Tuning.floor + Terrain.height(moved.x, moved.z), Tuning.ceiling)

    var edge = Tuning.corridor
    var depth = (moved.x.abs - edge * 0.6) / (edge * 0.4)
    if (depth > 0) moved.x = moved.x - depth * depth * Tuning.driftBack * moved.x.sign * dt
    moved.x = Math.clamp(moved.x, -edge, edge)

    if (Collision.hit(moved, Tuning.bodyRadius, Layer.a) != null) return crash_()

    position = moved
    rotation = Vec3.new(-pitch, yaw, roll)
  }

  crash_() {
    _crashes = _crashes + 1
    position = Vec3.new(_startX, Tuning.startHeight, 0)
    rotation = Vec3.zero
    _speed = Tuning.cruiseSpeed
    _drift = 0
  }

  save() { [position, rotation, _speed, _crashes, _stun, _drift] }

  load(state) {
    position = state[0]
    rotation = state[1]
    _speed = state[2]
    _crashes = state[3]
    _stun = state[4]
    _drift = state[5]
  }
}
