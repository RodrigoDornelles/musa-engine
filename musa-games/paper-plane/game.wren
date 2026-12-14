class Plane is Actor {
  construct new(startX) {
    super()
    position = Vec3.new(startX, 6, 0)
    _speed = 9
    _score = 0
    _next = 0
  }

  speed { _speed }
  score { _score }
  next { _next }

  steer(player, dt) {
    var turn = Input.axis(player, Axis.leftX)
    if (Input.held(player, Button.right)) turn = turn + 1
    if (Input.held(player, Button.left)) turn = turn - 1
    var climb = -Input.axis(player, Axis.leftY)
    if (Input.held(player, Button.up)) climb = climb + 1
    if (Input.held(player, Button.down)) climb = climb - 1
    turn = Math.clamp(turn, -1, 1)
    climb = Math.clamp(climb, -1, 1)

    var yaw = rotation.y - turn * 1.4 * dt
    var pitch = Math.clamp(-rotation.x + climb * 1.1 * dt, -0.9, 0.9)
    var roll = Math.lerp(rotation.z, turn * 0.8, Math.min(1, 6 * dt))
    if (climb == 0) pitch = pitch * (1 - Math.min(1, 1.5 * dt))

    var heading = Vec3.new(Math.sin(yaw) * Math.cos(pitch), Math.sin(pitch), Math.cos(yaw) * Math.cos(pitch))
    var boost = Input.held(player, Button.a) ? 7 : 0
    _speed = Math.clamp(_speed + (-heading.y * 9 - 0.6 + boost) * dt, 5, 24)

    var previousZ = position.z
    var moved = position + heading * (_speed * dt) + Vec3.new(0, -0.8 * dt, 0)
    if (moved.y < 1) {
      moved.y = 1
      pitch = Math.max(pitch, 0)
    }
    if (moved.y > 40) moved.y = 40
    position = moved
    rotation = Vec3.new(-pitch, yaw, roll)
    return previousZ
  }

  passGate(previousZ) {
    var gate = Course.gate(_next)
    if (previousZ < gate.z && position.z >= gate.z) {
      var offset = position - gate
      if (offset.x.abs < Course.halfWidth && offset.y.abs < Course.halfHeight) {
        _score = _score + 1
        Engine.log("gate %(_next + 1) passed, score %(_score)")
      }
      _next = _next + 1
    }
  }

  save() { [position, rotation, _speed, _score, _next] }

  load(state) {
    position = state[0]
    rotation = state[1]
    _speed = state[2]
    _score = state[3]
    _next = state[4]
  }
}

class Course {
  static halfWidth { 3.2 }
  static halfHeight { 3.2 }
  static spacing { 28 }
  static gate(index) {
    return Vec3.new(Math.sin(index * 1.7) * 11, 8 + Math.cos(index * 2.3) * 4, spacing * (index + 1))
  }
}

class PaperPlane3D is Game {
  construct new() {
    super()
    _planes = [Plane.new(-2), Plane.new(2)]
    _paper = Model.mesh(
      [Vec3.new(0, 0, 1.4), Vec3.new(-0.9, 0.05, -0.8), Vec3.new(0.9, 0.05, -0.8), Vec3.new(0, -0.18, -0.8), Vec3.new(0, 0, -0.6)],
      [0, 1, 4, 0, 4, 2, 0, 3, 4],
      Vec4.new(0.97, 0.97, 0.92, 1)
    )
    _redPaper = Model.mesh(
      [Vec3.new(0, 0, 1.4), Vec3.new(-0.9, 0.05, -0.8), Vec3.new(0.9, 0.05, -0.8), Vec3.new(0, -0.18, -0.8), Vec3.new(0, 0, -0.6)],
      [0, 1, 4, 0, 4, 2, 0, 3, 4],
      Vec4.new(0.95, 0.45, 0.4, 1)
    )
    _ground = Model.grid(2, 2, 4000, 16000, 0, 0, Vec4.white, 800)
    _ground.texture = Texture.checker(32, 16, Vec4.new(0.28, 0.5, 0.26, 1), Vec4.new(0.32, 0.56, 0.3, 1))
    _pillar = Model.cube(Vec3.new(1, 1, 1), Vec4.new(0.9, 0.55, 0.2, 1))
    _bar = Model.cube(Vec3.new(1, 1, 1), Vec4.new(0.95, 0.8, 0.25, 1))
    _rock = Model.sphere(6, 10, 1, Vec4.new(0.5, 0.5, 0.52, 1))
    Camera.setTarget(_planes[Multiplayer.playerId % 2], Vec3.new(0, 2.2, -7))
    Camera.fov = 65
  }

  update(dt) {
    var i = 0
    for (plane in _planes) {
      var previousZ = plane.steer(i, dt)
      plane.passGate(previousZ)
      i = i + 1
    }
  }

  draw() {
    Draw.clear(Vec4.new(0.55, 0.75, 0.95, 1))
    Draw.light(Vec3.new(-0.4, -1, -0.5), Vec3.new(0.85, 0.85, 0.8), Vec3.new(0.35, 0.38, 0.45))
    Draw.model(_ground, Vec3.zero)

    var lead = _planes[Multiplayer.playerId % 2].next
    var first = Math.max(0, lead - 1)
    for (g in first...(first + 8)) {
      var gate = Course.gate(g)
      var top = gate.y + Course.halfHeight
      var width = Course.halfWidth + 0.4
      Draw.model(_pillar, Vec3.new(gate.x - width, top / 2, gate.z), Vec3.zero, Vec3.new(0.4, top / 2, 0.4))
      Draw.model(_pillar, Vec3.new(gate.x + width, top / 2, gate.z), Vec3.zero, Vec3.new(0.4, top / 2, 0.4))
      Draw.model(_bar, Vec3.new(gate.x, top, gate.z), Vec3.zero, Vec3.new(width + 0.4, 0.4, 0.4))
    }

    for (r in 0...12) {
      var z = r * 40 + 20
      Draw.model(_rock, Vec3.new(Math.sin(r * 3.1) * 40, 0.6, z), Vec3.zero, Vec3.new(2 + (r % 3), 1.5 + (r % 2), 2 + (r % 4)))
    }

    Draw.actor(_paper, _planes[0])
    Draw.actor(_redPaper, _planes[1])
  }

  save() {
    var state = []
    for (plane in _planes) state.add(plane.save())
    return state
  }

  load(state) {
    for (i in 0..._planes.count) _planes[i].load(state[i])
  }
}

Game.capacity = 1024
Game.run(PaperPlane3D.new())
