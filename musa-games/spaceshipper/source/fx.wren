import "source/tuning" for Tuning

class Stars {
  construct new() {
    _model = Model.cube(Vec3.new(0.21, 0.21, 0.21), Vec4.new(0.9, 0.94, 1, 1))
    _model.tint = Tuning.white
    _list = []
    for (i in 0...56) {
      _list.add([Random.range(-90, 90), Random.range(-55, 55), Random.range(150, 340), Random.range(0.04, 0.16), Random.range(0.35, 0.95)])
    }
  }

  update(dt, scroll) {
    for (s in _list) {
      s[0] = s[0] - scroll * s[3] * dt * 60
      if (s[0] < -90) {
        s[0] = s[0] + 180
        s[1] = Random.range(-55, 55)
        s[2] = Random.range(150, 340)
      }
    }
  }

  draw(anchor) {
    for (s in _list) Draw.model(_model, Vec3.new(s[0], s[1], s[2] + anchor), Vec3.zero, Vec3.new(s[4], s[4], s[4]))
  }

  save() { _list.map {|s| s.toList }.toList }

  load(data) { _list = data.map {|s| s.toList }.toList }
}

class Planets {
  static defs {
    return [
      [Vec4.new(0.22, 0.16, 0.42, 1), Vec4.new(0.55, 0.42, 0.82, 1), -34, 3.5, 165, 2.4],
      [Vec4.new(0.18, 0.22, 0.38, 1), Vec4.new(0.38, 0.48, 0.72, 1), 38, 11, 235, 1.8],
      [Vec4.new(0.32, 0.14, 0.12, 1), Vec4.new(0.72, 0.38, 0.22, 1), 14, 14.5, 145, 1.4],
      [Vec4.new(0.12, 0.18, 0.28, 1), Vec4.new(0.28, 0.36, 0.58, 1), -22, 7.5, 205, 1.1]
    ]
  }

  static sphere(body, glow) {
    var n = 15
    var grid = Voxels.new(n, n, n, 2 / n, [body, glow])
    var mid = (n - 1) / 2
    for (z in 0...n) for (y in 0...n) for (x in 0...n) {
      var dx = x - mid
      var dy = y - mid
      var dz = z - mid
      if (dx * dx + dy * dy + dz * dz > 7.5 * 7.5) continue
      grid.set(x, y, z, dy + dz * -0.6 > 3.2 ? 2 : 1)
    }
    return grid.model
  }

  construct new() {
    _bodies = Planets.defs.map {|d| Planets.sphere(d[0], d[1]) }.toList
    _list = Planets.defs.map {|d| [d[2], d[3], d[4]] }.toList
  }

  update(dt, scroll) {
    var defs = Planets.defs
    for (i in 0..._list.count) {
      var p = _list[i]
      p[2] = p[2] - scroll * 0.35 * dt * 60
      if (p[2] < 60) {
        p[2] = p[2] + 260
        p[0] = defs[i][2] + Random.range(-8, 8)
        p[1] = defs[i][3] + Random.range(-2.5, 2.5)
      }
    }
  }

  draw(anchor) {
    var defs = Planets.defs
    for (i in 0..._list.count) {
      var p = _list[i]
      var s = defs[i][5] * 4
      var at = Vec3.new(p[0], p[1], p[2] + anchor)
      Draw.model(_bodies[i], at, Vec3.zero, Vec3.new(s, s, s))
    }
  }

  save() { _list.map {|p| p.toList }.toList }

  load(data) { _list = data.map {|p| p.toList }.toList }
}

class Fx {
  static boostKind { 0 }
  static sparkKind { 1 }
  static emberKind { 2 }
  static flashKind { 3 }
  static smokeKind { 4 }
  static slots { [[0, 18], [18, 40], [40, 54], [54, 66], [66, 72]] }

  construct new() {
    _stars = Stars.new()
    _planets = Planets.new()
    _scroll = 0.5
    _anchor = 0
    _kinds = [
      [layer_(1, 0.72, 0.18, 0.06, 0.06, 0.35, 0), layer_(1, 0.95, 0.55, 0.03, 0.03, 0.22, -0.12)],
      [layer_(1, 0.95, 0.55, 0.025, 0.025, 0.42, 0), layer_(1, 1, 0.85, 0.012, 0.012, 0.65, 0)],
      [layer_(1, 0.62, 0.18, 0.06, 0.06, 0.06, 0), layer_(0.85, 0.45, 0.12, 0.04, 0.04, 0.04, 0)],
      [layer_(1, 0.98, 0.82, 0.07, 0.07, 0.07, 0), layer_(1, 1, 0.92, 0.03, 0.03, 0.28, 0)],
      [layer_(0.35, 0.32, 0.38, 0.09, 0.09, 0.09, 0), layer_(0.22, 0.2, 0.24, 0.06, 0.06, 0.06, 0)]
    ]
    _kinds[4][0][0].tint = Vec4.white
    _kinds[4][1][0].tint = Vec4.white
    _flashes = [
      Model.cube(Vec3.new(0.14, 0.14, 0.14), Vec4.new(1, 0.98, 0.88, 1)),
      Model.cube(Vec3.new(0.31, 0.31, 0.31), Vec4.new(1, 0.82, 0.18, 1)),
      Model.cube(Vec3.new(0.475, 0.475, 0.475), Vec4.new(0.85, 0.28, 0.08, 1))
    ]
    for (m in _flashes) m.tint = Tuning.glow
    _particles = []
    for (i in 0...72) _particles.add(blank_(kindOf_(i)))
    _blasts = []
    for (i in 0...12) _blasts.add([0, 0, 0, 0, 1, 0.3, 0, 0])
    _smokeTimer = 0
    _fire = 0
    _shake = 0
    _sx = 0
    _sy = 0
  }

  layer_(r, g, b, sx, sy, sz, oz) {
    var model = Model.cube(Vec3.new(0.5, 0.5, 0.5), Vec4.new(r, g, b, 1))
    model.tint = Tuning.glow
    return [model, sx, sy, sz, oz]
  }

  shakeX { _sx }
  shakeY { _sy }

  shake(value) {
    if (value > _shake) _shake = value
  }

  hit() {
    _fire = 180
    shake(1)
  }

  stars { _stars }
  planets { _planets }
  scroll=(value) { _scroll = value }
  anchor=(value) { _anchor = value }

  kindOf_(i) {
    var s = Fx.slots
    for (k in 0...5) if (i >= s[k][0] && i < s[k][1]) return k
    return 4
  }

  blank_(kind) { [kind, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0] }

  spawn_(kind, x, y, z, vx, vy, vz, life, size, spin) {
    for (p in _particles) {
      if (p[1] != 0 || p[0] != kind) continue
      p[1] = 1
      p[2] = x
      p[3] = y
      p[4] = z
      p[5] = vx
      p[6] = vy
      p[7] = vz
      p[8] = life
      p[9] = life
      p[10] = size
      p[11] = spin
      return true
    }
    return false
  }

  jitter_(v, r) { v + Random.range(-r, r) }

  burst_(speed) {
    var yaw = Random.range(0, 6.283185)
    var pitch = Random.range(-0.95, 0.95)
    var cp = Math.cos(pitch)
    return Vec3.new(Math.cos(yaw) * cp * speed, Math.sin(pitch) * speed, Math.sin(yaw) * cp * speed)
  }

  explode(pos, big) {
    for (b in _blasts) {
      if (b[0] != 0) continue
      b[0] = 1
      b[1] = pos.x
      b[2] = pos.y
      b[3] = pos.z
      b[4] = big ? 30 : 20
      b[5] = b[4]
      b[6] = big ? 0.45 : 0.28
      b[7] = Random.range(-0.25, 0.25)
      if (big) shake(0.55)
      break
    }
    var x = pos.x
    var y = pos.y
    var z = pos.z
    for (n in 0...(big ? 8 : 4)) {
      var d = burst_(Random.range(0.04, big ? 0.18 : 0.12))
      spawn_(3, jitter_(x, 0.08), jitter_(y, 0.08), jitter_(z, 0.08), d.x, d.y, d.z, Random.integer(6, 12), Random.range(0.7, 1.3), Random.range(-0.4, 0.4))
    }
    for (n in 0...(big ? 18 : 10)) {
      var d = burst_(Random.range(big ? 0.22 : 0.14, big ? 0.58 : 0.38))
      spawn_(1, jitter_(x, 0.12), jitter_(y, 0.12), jitter_(z, 0.12), d.x, d.y, d.z, Random.integer(14, big ? 28 : 22), Random.range(0.45, 1), Random.range(-0.4, 0.4))
    }
    for (n in 0...(big ? 10 : 6)) {
      var d = burst_(Random.range(0.08, big ? 0.32 : 0.22))
      spawn_(2, jitter_(x, 0.16), jitter_(y, 0.16), jitter_(z, 0.16), d.x, d.y + Random.range(0.02, 0.12), d.z, Random.integer(18, big ? 36 : 28), Random.range(0.35, 0.85), Random.range(-0.4, 0.4))
    }
    for (n in 0...(big ? 6 : 3)) {
      var d = burst_(Random.range(0.03, big ? 0.14 : 0.09))
      spawn_(4, jitter_(x, 0.1), jitter_(y, 0.1), jitter_(z, 0.1), d.x, (d.y + Random.range(0.04, 0.16)) * 0.6, d.z, Random.integer(22, big ? 40 : 32), Random.range(0.55, big ? 1.4 : 1), Random.range(-0.4, 0.4))
    }
  }

  smoke(pos) { smoke(pos, 0) }

  smoke(pos, severity) {
    spawn_(4, jitter_(pos.x, 0.08), jitter_(pos.y, 0.05), jitter_(pos.z, 0.1),
      Random.range(-0.015, 0.015), Random.range(0.01, 0.035), -Random.range(0.05, 0.15),
      Random.integer(35, 55), Random.range(0.6, 1) + severity * 0.3, Random.range(-0.3, 0.3))
    if (severity > 0.55) {
      spawn_(0, jitter_(pos.x, 0.08), jitter_(pos.y, 0.05), jitter_(pos.z, 0.1),
        Random.range(-0.03, 0.03), Random.range(0.02, 0.05), -Random.range(0.3, 0.6),
        Random.integer(10, 18), Random.range(0.5, 0.9) + severity * 0.4, Random.range(-0.4, 0.4))
    }
  }

  damage(pos, hitsLeft, hitsRight) {
    var severity = Math.clamp((hitsLeft + hitsRight) * 100 / 500, 0, 1)
    if (_fire > 0) {
      severity = Math.max(severity, _fire / 180)
      _fire = _fire - 1
    }
    var right = hitsRight > 0 && hitsRight < 3
    var left = hitsLeft > 0 && hitsLeft < 3
    if (!right && !left) return
    _smokeTimer = _smokeTimer - 1
    if (_smokeTimer > 0) return
    _smokeTimer = (10 - 7 * severity).floor
    var ox = 1.1
    if (right && left) {
      ox = Random.integer(0, 1) == 0 ? 1.1 : -1.1
    } else if (left) {
      ox = -1.1
    }
    var at = Vec3.new(pos.x + ox, pos.y, pos.z + 0.3)
    spawn_(4, jitter_(at.x, 0.08), jitter_(at.y, 0.05), jitter_(at.z, 0.1),
      Random.range(-0.015, 0.015), Random.range(0.01, 0.035), -Random.range(0.05, 0.15),
      Random.integer(35, 55), Random.range(0.6, 1) + severity * 0.3, Random.range(-0.3, 0.3))
    if (severity > 0.55) {
      spawn_(0, jitter_(at.x, 0.08), jitter_(at.y, 0.05), jitter_(at.z, 0.1),
        Random.range(-0.03, 0.03), Random.range(0.02, 0.05), -Random.range(0.3, 0.6),
        Random.integer(10, 18), Random.range(0.5, 0.9) + severity * 0.4, Random.range(-0.4, 0.4))
    }
  }

  boost(pos) { boost(pos, 1) }

  boost(pos, power) {
    for (n in 0...(power > 0.5 ? 3 : 1)) {
      spawn_(0, jitter_(pos.x, 0.12), jitter_(pos.y, 0.08), jitter_(pos.z, 0.05),
        Random.range(-0.04, 0.04), Random.range(-0.03, 0.03), -Random.range(0.35, 0.75) - power * 0.4,
        Random.integer(8, 16), Random.range(0.5, 1.1) + power * 0.5, Random.range(-0.4, 0.4))
    }
  }

  debris(pos) {
    var ang = Random.range(0, 6.28)
    var spd = Random.range(0.06, 0.22)
    spawn_(2, jitter_(pos.x, 0.06), jitter_(pos.y, 0.06), jitter_(pos.z, 0.06),
      Math.cos(ang) * spd, Random.range(0.02, 0.14), Math.sin(ang) * spd,
      Random.integer(12, 24), Random.range(0.25, 0.55), Random.range(-0.4, 0.4))
  }

  ease_(a, b, k, f) { a + (b - a) * (1 - (1 - k).pow(f)) }

  update(dt) {
    var f = dt * 60
    if (_shake > 0) {
      _shake = Math.max(0, _shake - 0.06 * f)
      _sx = Random.range(-_shake, _shake) * 0.6
      _sy = Random.range(-_shake, _shake) * 0.6
    } else {
      _sx = 0
      _sy = 0
    }
    _stars.update(dt, _scroll)
    _planets.update(dt, _scroll)
    for (b in _blasts) {
      if (b[0] == 0) continue
      b[5] = b[5] - f
      if (b[5] <= 0) b[0] = 0
    }
    for (p in _particles) {
      if (p[1] == 0) continue
      p[8] = p[8] - f
      p[2] = p[2] + p[5] * f
      p[3] = p[3] + p[6] * f
      p[4] = p[4] + p[7] * f
      var k = p[0]
      if (k == 0) {
        p[7] = p[7] - 0.02 * f
        p[10] = ease_(p[10], 0.15, 0.12, f)
      } else {
        var drag = [0, 0.90, 0.94, 0.86, 0.96][k].pow(f)
        p[5] = p[5] * drag
        p[6] = p[6] * drag
        p[7] = p[7] * drag
        if (k == 1) {
          p[6] = p[6] - 0.008 * f
          p[10] = ease_(p[10], 0.08, 0.10, f)
        } else if (k == 2) {
          p[6] = p[6] - 0.012 * f
          p[10] = ease_(p[10], 0.04, 0.06, f)
        } else if (k == 3) {
          p[10] = ease_(p[10], 0.02, 0.18, f)
        } else {
          p[6] = p[6] + 0.006 * f
          p[10] = ease_(p[10], 1.6, 0.04, f)
        }
      }
      if (p[8] <= 0) p[1] = 0
    }
  }

  drawBackground() {
    _planets.draw(_anchor)
    _stars.draw(_anchor)
  }

  drawParticles() {
    for (b in _blasts) {
      if (b[0] == 0) continue
      var prog = 1 - b[5] / b[4]
      var sc = b[6] * (0.35 + Math.sin(prog * 3.141592) * 2.4) * (1 - prog * 0.35)
      var at = Vec3.new(b[1], b[2], b[3])
      var rot = Vec3.new(prog * 0.8, b[7] + prog * 1.6, 0)
      for (m in _flashes) Draw.model(m, at, rot, Vec3.new(sc, sc, sc))
    }
    for (p in _particles) {
      if (p[1] == 0) continue
      var fade = p[8] / p[9]
      var s = p[10] * fade * fade
      var age = 1 - fade
      var k = p[0]
      var layers = _kinds[k]
      var rot = Vec3.zero
      var sz = Vec3.new(s, s, s)
      if (k == 0) {
        sz = Vec3.new(s * 0.7, s * 0.7, s * 1.8)
      } else if (k == 1) {
        rot = Vec3.new(age * 2.1 + p[11], age * 3.2, p[11] * 0.5)
        sz = Vec3.new(s * 0.35, s * 0.35, s * 2.8)
      } else if (k == 2) {
        rot = Vec3.new(age * 1.4, age * 2 + p[11], p[11])
      } else if (k == 3) {
        rot = Vec3.new(age * 4, age * 5, age * 2)
        sz = Vec3.new(s * 1.2, s * 1.2, s * 1.2)
      } else {
        rot = Vec3.new(age * 0.6, age * 0.9 + p[11], 0)
        sz = Vec3.new(s * 1.1, s * 1.1, s * 0.85)
      }
      for (d in layers) Draw.model(d[0], Vec3.new(p[2], p[3], p[4] + d[4] * sz.z), rot, Vec3.new(sz.x * d[1], sz.y * d[2], sz.z * d[3]))
    }
  }

  draw() {
    drawBackground()
    drawParticles()
  }

  save() { [_stars.save(), _planets.save(), _particles.map {|p| p.toList }.toList, _blasts.map {|b| b.toList }.toList, _scroll, _shake, _fire, _smokeTimer, _sx, _sy] }

  load(s) {
    _stars.load(s[0])
    _planets.load(s[1])
    _particles = s[2].map {|p| p.toList }.toList
    _blasts = s[3].map {|b| b.toList }.toList
    _scroll = s[4]
    _shake = s[5]
    _fire = s[6]
    _smokeTimer = s[7]
    _sx = s[8]
    _sy = s[9]
  }
}
