import "source/tuning" for Tuning
import "source/catalog" for Catalog

class ShipMesh {
  static faces { [[1, 3, 7, 5], [0, 4, 6, 2], [2, 6, 7, 3], [0, 1, 5, 4], [4, 5, 7, 6], [0, 2, 3, 1]] }

  static intact(box, left, right, strip) {
    if (box[7] == -1) return !strip
    if (box[7] == 0 || box[0].abs < 0.05) return true
    return (box[0] < 0 ? left : right) < box[7]
  }

  static build(boxes, left, right, accent, color) { build(boxes, left, right, accent, color, false) }

  static build(boxes, left, right, accent, color, strip) {
    var positions = []
    var indices = []
    for (box in boxes) {
      if (box[6] != accent || !intact(box, left, right, strip)) continue
      var base = positions.count
      for (i in 0...8) {
        var sx = (i & 1) == 0 ? -1 : 1
        var sy = (i & 2) == 0 ? -1 : 1
        var sz = (i & 4) == 0 ? -1 : 1
        positions.add(Vec3.new(box[0] + sx * box[3] / 2, box[1] + sy * box[4] / 2, box[2] + sz * box[5] / 2))
      }
      for (f in faces) {
        indices.addAll([base + f[0], base + f[1], base + f[2], base + f[0], base + f[2], base + f[3]])
      }
    }
    if (positions.count == 0) return null
    return Model.mesh(positions, indices, color)
  }

  static show(loadout, x, y, size, time) {
    if (__cache == null) __cache = {}
    var key = loadout.join(",")
    if (!__cache.containsKey(key)) {
      var boxes = Catalog.boxes(loadout)
      var color = Catalog.color(loadout)
      __cache[key] = [build(boxes, 0, 0, false, color.primary), build(boxes, 0, 0, true, color.accent)]
    }
    for (model in __cache[key]) {
      if (model != null) Draw.model(model, Vec3.new(x, y, 0), Vec3.new(-0.3, time * 0.9, 0), Vec3.new(size, size, size))
    }
  }
}

class Ship is Actor {
  construct new() {
    super()
    _cache = {}
    _loadout = [0, 0, 0, 0, 0, 0]
    _stats = Catalog.stats(_loadout, [0, 0, 0, 0])
    _boxes = Catalog.boxes(_loadout)
    reset_()
  }

  equip(progress) {
    _loadout = progress.loadout.toList
    _stats = progress.stats
    _boxes = Catalog.boxes(_loadout)
  }

  launch(progress) {
    equip(progress)
    reset_()
  }

  reset_() {
    position = Vec3.new(0, 0.6, 0)
    _vx = 0
    _vy = 0
    _roll = 0
    _pitch = 0
    _speed = Tuning.baseSpeed
    _cool = 0
    _lives = _stats["lives"]
    _left = 0
    _right = 0
    _dmgLeft = 0
    _dmgRight = 0
    _invuln = 0
    _time = 0
    _boosting = false
    _fate = 0
    _dir = 1
    _angle = 0
    _cx = 0
    _cy = 0
    _shots = []
  }

  lives { _lives }
  maxLives { _stats["lives"] }
  alive { _lives > 0 && _fate == 0 }
  fate { _fate }
  speed { _speed }
  boosting { _boosting }
  hitsLeft { _left }
  hitsRight { _right }
  invulnerable { _invuln > 0 }

  down_(player, button, other) { Input.held(player, button) || Input.held(player, other) }

  stick_(player, axis, minus, plus) {
    if (Input.held(player, minus)) return -1
    if (Input.held(player, plus)) return 1
    var value = Input.axis(player, axis)
    return value.abs > 0.25 ? value : 0
  }

  update(dt, player, wave) {
    _time = _time + dt
    if (_invuln > 0) _invuln = _invuln - dt
    var f = dt * 60
    var ix = stick_(player, Axis.leftX, Button.left, Button.right)
    var up = -stick_(player, Axis.leftY, Button.up, Button.down)
    _boosting = down_(player, Button.b, Button.r2)

    var target = Tuning.baseSpeed * _stats["speed"] + wave * 0.03
    if (_boosting) {
      target = target * 2.1
    } else if (down_(player, Button.l, Button.l2)) {
      target = target * 0.45
    }
    _speed = Math.lerp(_speed, target, Math.min(1, 0.08 * f))

    var pull = Math.clamp((_dmgRight - _dmgLeft) / 400, -1, 1)
    var severity = Math.clamp((_dmgLeft + _dmgRight) / 500, 0, 1)
    var wobbleX = Math.sin(_time * 4.2) * severity
    var wobbleY = Math.cos(_time * 3) * severity
    var accel = Tuning.shipAccel * 60 * _stats["speed"]
    var k = Math.min(1, 0.35 * f)
    _vx = Math.lerp(_vx, -ix * accel + pull * accel * 0.6 + wobbleX * accel * 0.3, k)
    _vy = Math.lerp(_vy, up * accel * 0.85 + wobbleY * accel * 0.2, k)
    var x = Math.clamp(position.x + _vx * dt, -Tuning.boundsX, Tuning.boundsX)
    var y = Math.clamp(position.y + _vy * dt, Tuning.boundsYLow, Tuning.boundsYHigh)
    var r = Math.min(1, 0.2 * f)
    _roll = Math.lerp(_roll, ix * 0.7 + pull * 0.5 + wobbleX * 0.25, r)
    _pitch = Math.lerp(_pitch, up * 0.35 + wobbleY * 0.15, r)
    position = Vec3.new(x, y, position.z + _speed * 60 * dt)
    rotation = Vec3.new(-_pitch, 0, _roll)

    if (_cool > 0) _cool = _cool - dt
    if (alive && _cool <= 0 && down_(player, Button.a, Button.r)) {
      shoot_()
      _cool = (_stats["cooldown"] + (_lives <= 1 ? 2 : 0)) / 60
    }
  }

  shoot_() {
    var count = _stats["bullets"]
    var spread = _stats["spread"]
    var worst = Math.max(_left, _right)
    var speed = _speed * 60 + 120 - worst * 25
    for (i in 0...count) {
      var t = i - (count - 1) / 2
      var lateral = t * (1.2 + spread * 2)
      if (lateral < 0 && _left >= 2) continue
      if (lateral > 0 && _right >= 2) continue
      _shots.add([position + Vec3.new(lateral, 0, 1.2), Vec3.new(t * spread * 8, 0, speed), _stats["damage"]])
    }
  }

  fire() {
    var shots = _shots
    _shots = []
    return shots
  }

  hurt(side, weight) {
    if (_invuln > 0 || !alive) return false
    _invuln = 1.2
    _lives = _lives - 1
    if (side < 0) {
      _left = Math.min(3, _left + weight)
      _dmgLeft = _dmgLeft + 100 * weight
    } else if (side > 0) {
      _right = Math.min(3, _right + weight)
      _dmgRight = _dmgRight + 100 * weight
    }
    if (_lives <= 0) {
      _fate = 2
    } else if ((_left >= 3 && _right == 0) || (_right >= 3 && _left == 0)) {
      _fate = 1
      _dir = _right >= 3 ? 1 : -1
      _angle = 0
      _cx = position.x
      _cy = position.y
      _shots = []
    }
    return true
  }

  spin(dt) {
    var f = dt * 60
    _angle = _angle + 0.06 * _dir * f
    _roll = _roll + 0.55 * _dir * f
    _time = _time + dt
    _speed = Math.lerp(_speed, Tuning.baseSpeed * 0.5, Math.min(1, 0.08 * f))
    var x = _cx + (Math.cos(_angle) - 1) * 1.4 * _dir
    var y = _cy + Math.sin(_angle) * 0.7
    position = Vec3.new(x, y, position.z + _speed * 60 * dt)
    rotation = Vec3.new(-_pitch, 0, _roll)
  }

  drift(dt) {
    _speed = Math.lerp(_speed, Tuning.baseSpeed * 0.5, Math.min(1, 0.08 * dt * 60))
    position = Vec3.new(position.x, position.y, position.z + _speed * 60 * dt)
  }

  vanish() { _fate = 2 }

  model_(accent) {
    var key = 0
    for (v in _loadout) key = key * 8 + v
    var strip = (_left >= 2 || _right >= 2) && _lives <= 1
    key = (((key * 4 + _left) * 4 + _right) * 2 + (strip ? 1 : 0)) * 2 + (accent ? 1 : 0)
    if (!_cache.containsKey(key)) {
      var color = Catalog.color(_loadout)
      _cache[key] = ShipMesh.build(_boxes, _left, _right, accent, accent ? color.accent : color.primary, strip)
    }
    return _cache[key]
  }

  draw() {
    if (_fate == 2 || _lives <= 0) return
    if (_fate == 0 && _invuln > 0 && ((_invuln * 14).floor % 2) == 0) return
    for (accent in [false, true]) {
      var model = model_(accent)
      if (model != null) Draw.model(model, position, rotation, scale)
    }
    if (_fate == 0) drawThruster_()
  }

  drawThruster_() {
    if (__thruster == null) {
      __thruster = [Model.cube(Vec3.new(0.5, 0.5, 0.5), Vec4.new(1, 0.6, 0.15, 1)), Model.cube(Vec3.new(0.5, 0.5, 0.5), Vec4.new(1, 0.9, 0.5, 1))]
      __thruster[0].tint = Vec4.new(1.6, 1.6, 1.6, 1)
      __thruster[1].tint = Vec4.new(1.6, 1.6, 1.6, 1)
    }
    var pulse = 0.75 + Math.sin(_time * 36) * 0.2 + (_boosting ? 0.6 : 0)
    var at = position - Vec3.new(0, 0, 1.15)
    Draw.model(__thruster[0], at, rotation, Vec3.new(0.24, 0.18, 0.5 * pulse))
    Draw.model(__thruster[1], at + Vec3.new(0, 0, -0.28 * pulse), rotation, Vec3.new(0.12, 0.1, 0.4 * pulse))
  }

  save() {
    return [position.x, position.y, position.z, _vx, _vy, _roll, _pitch, _speed, _cool, _lives, _left, _right, _dmgLeft, _dmgRight, _invuln, _time, _boosting ? 1 : 0, _fate, _dir, _angle, _cx, _cy]
  }

  load(s) {
    position = Vec3.new(s[0], s[1], s[2])
    _vx = s[3]
    _vy = s[4]
    _roll = s[5]
    _pitch = s[6]
    _speed = s[7]
    _cool = s[8]
    _lives = s[9]
    _left = s[10]
    _right = s[11]
    _dmgLeft = s[12]
    _dmgRight = s[13]
    _invuln = s[14]
    _time = s[15]
    _boosting = s[16] == 1
    _fate = s[17]
    _dir = s[18]
    _angle = s[19]
    _cx = s[20]
    _cy = s[21]
    _shots = []
    rotation = Vec3.new(-_pitch, 0, _roll)
  }
}

class Bullets {
  construct new() {
    _pos = []
    _vel = []
    _age = []
    _damage = []
    _model = Model.cube(Vec3.new(0.5, 0.5, 0.5), Vec4.new(0.35, 1, 0.55, 1))
    _core = Model.cube(Vec3.new(0.5, 0.5, 0.5), Vec4.new(0.9, 1, 0.9, 1))
    _model.tint = Vec4.new(1.5, 1.5, 1.5, 1)
    _core.tint = Vec4.new(1.5, 1.5, 1.5, 1)
  }

  list { _pos }
  damage(i) { _damage[i] }
  count { _pos.count }

  spawn(pos, vel, damage) {
    if (_pos.count >= Tuning.maxBullets) return
    _pos.add(pos)
    _vel.add(vel)
    _age.add(0)
    _damage.add(damage)
  }

  update(dt) {
    var i = _pos.count - 1
    while (i >= 0) {
      _pos[i] = _pos[i] + _vel[i] * dt
      _age[i] = _age[i] + dt
      if (_age[i] > 1) kill(i)
      i = i - 1
    }
  }

  kill(i) {
    for (list in [_pos, _vel, _age, _damage]) list.removeAt(i)
  }

  draw() {
    var size = Vec3.new(0.12, 0.12, 1.1)
    var core = Vec3.new(0.05, 0.05, 0.5)
    for (p in _pos) {
      Draw.model(_model, p, Vec3.zero, size)
      Draw.model(_core, p, Vec3.zero, core)
    }
  }

  save() { (0..._pos.count).map {|i| [_pos[i], _vel[i], _age[i], _damage[i]] }.toList }

  load(s) {
    _pos = s.map {|b| b[0] }.toList
    _vel = s.map {|b| b[1] }.toList
    _age = s.map {|b| b[2] }.toList
    _damage = s.map {|b| b[3] }.toList
  }
}
