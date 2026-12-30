import "source/tuning" for Tuning
import "source/ship" for ShipMesh
import "source/sfx" for Sfx

class Rock {
  static grid { 5 }
  static cell { 0.3 }
  static maxCount { 16 }
  static shades { 12 }
  static palette {
    if (__palette == null) {
      __palette = []
      for (i in 0...shades) {
        var t = (i + 0.5) / shades
        __palette.add(Vec4.new(0.4 + 0.24 * t, 0.36 + 0.2 * t, 0.32 + 0.18 * t, 1))
      }
    }
    return __palette
  }
  static hash(x, y, z, seed) { ((x * 73856093) ^ (y * 19349663) ^ (z * 83492791) ^ seed) & 255 }
  static dirs { [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]] }
}

class Shapes {
  static fighter {
    if (__fighter == null) {
      var boxes = [
        [0, 0, 0, 0.85, 0.42, 0.9, 0, 0],
        [0, 0, -0.5, 0.32, 0.32, 0.45, 1, 0],
        [0, 0.14, 0.35, 0.22, 0.16, 0.4, 2, 0],
        [-0.85, 0, 0, 0.7, 0.08, 0.5, 3, 0],
        [0.85, 0, 0, 0.7, 0.08, 0.5, 3, 0],
        [-1.2, 0, 0, 0.22, 0.28, 0.3, 4, 0],
        [1.2, 0, 0, 0.22, 0.28, 0.3, 4, 0]
      ]
      var colors = [Vec4.new(0.85, 0.2, 0.18, 1), Vec4.new(1, 0.45, 0.15, 1), Vec4.new(0.55, 0.12, 0.12, 1), Vec4.new(0.72, 0.18, 0.16, 1), Vec4.new(0.95, 0.75, 0.15, 1)]
      __fighter = []
      for (g in 0...5) __fighter.add(ShipMesh.build(boxes, 0, 0, g, colors[g]))
    }
    return __fighter
  }
}

class VoxelAsteroid {
  construct new(seed) {
    _seed = seed
    _grid = Voxels.new(Rock.grid, Rock.grid, Rock.grid, Rock.cell, Rock.palette)
    generate_()
  }

  construct restore(seed, cells) {
    _seed = seed
    _grid = Voxels.new(Rock.grid, Rock.grid, Rock.grid, Rock.cell, Rock.palette)
    _grid.cells = cells
  }

  count { _grid.count }
  cells { _grid.cells }
  model { _grid.model }

  shade_(x, y, z) { 1 + (Rock.hash(x, y, z, _seed) * Rock.shades / 256).floor }

  pick_(n) {
    var g = Rock.grid
    for (z in 0...g) for (y in 0...g) for (x in 0...g) {
      if (_grid.get(x, y, z) == 0) continue
      if (n == 0) return [x, y, z]
      n = n - 1
    }
    return null
  }

  generate_() {
    var g = Rock.grid
    var mid = (g / 2).floor
    var target = 6 + Rock.hash(mid, mid, mid, _seed) % (Rock.maxCount - 5)
    _grid.set(mid, mid, mid, shade_(mid, mid, mid))
    var count = 1
    var fails = 0
    while (count < target && fails < 80) {
      var o = pick_(Rock.hash(_seed, count, fails, 0) % count)
      if (o == null) break
      var d = Rock.dirs[Rock.hash(o[0], o[1], o[2], _seed + fails) % 6]
      var nx = o[0] + d[0]
      var ny = o[1] + d[1]
      var nz = o[2] + d[2]
      if (!_grid.inside(nx, ny, nz) || _grid.get(nx, ny, nz) != 0) {
        fails = fails + 1
      } else {
        _grid.set(nx, ny, nz, shade_(nx, ny, nz))
        count = count + 1
        fails = 0
      }
    }
  }

  radius {
    var best = 0
    for (z in 0...Rock.grid) for (y in 0...Rock.grid) for (x in 0...Rock.grid) {
      if (_grid.get(x, y, z) == 0) continue
      var d = _grid.center(x, y, z).length + Rock.cell * 0.866
      if (d > best) best = d
    }
    return best
  }

  carve(point, reach) { _grid.carve(point, reach) }
}

class Foe {
  construct new(rock) {
    _rock = rock
    _hp = 1
    _scale = 1
    _radius = 0.9
    _x = 0
    _y = 0
    _z = 0
    _ry = 0
    _spin = 0
    _weave = 0
    _phase = 0
    _seed = 0
    _rx = 0
    _rz = 0
  }

  rock { _rock }
  x { _x }
  y { _y }
  z { _z }
  radius { _radius }
  scale { _scale }
  ry { _ry }
  phase { _phase }
  hp { _hp }
  hp=(v) { _hp = v }
  voxels { _voxels }
  position { Vec3.new(_x, _y, _z) }

  place(x, y, z) {
    _x = x
    _y = y
    _z = z
    _rx = Random.range(0, 6.28)
    _ry = Random.range(0, 6.28)
    _rz = Random.range(0, 6.28)
    _spin = Random.range(-0.05, 0.05) * 60
    _weave = Random.range(0.008, 0.03) * 60
    _phase = Random.range(0, Math.tau)
    if (_rock) {
      _scale = Random.range(0.85, 1.25)
      _seed = Random.integer(1, 999999)
      _voxels = VoxelAsteroid.new(_seed)
      refresh_()
    }
  }

  refresh_() { _radius = _voxels.radius * _scale }

  step(dt, drift) {
    _z = _z - drift * dt * (_rock ? 0.7 : 1)
    _phase = _phase + _weave * dt
    _x = _x + Math.sin(_phase) * 2.4 * dt
    _ry = _ry + _spin * dt
    if (!_rock) _rx = _rx + _spin * 0.5 * dt
  }

  carve(point, reach) {
    var d = point - position
    var c = Math.cos(_ry)
    var s = Math.sin(_ry)
    var local = Vec3.new((d.x * c - d.z * s) / _scale, d.y / _scale, (d.x * s + d.z * c) / _scale)
    var removed = _voxels.carve(local, reach)
    if (removed > 0 && _voxels.count > 0) refresh_()
    return removed
  }

  draw() {
    if (_rock) {
      Draw.model(_voxels.model, position, Vec3.new(0, _ry, 0), Vec3.new(_scale, _scale, _scale))
    } else {
      for (m in Shapes.fighter) Draw.model(m, position, Vec3.new(_rx, _ry, _rz), Vec3.one)
    }
  }

  save() { [_rock ? 1 : 0, _x, _y, _z, _ry, _spin, _weave, _phase, _scale, _hp, _seed, _rock ? _voxels.cells : [], _rx, _rz] }

  load(s) {
    _rock = s[0] == 1
    _x = s[1]
    _y = s[2]
    _z = s[3]
    _ry = s[4]
    _spin = s[5]
    _weave = s[6]
    _phase = s[7]
    _scale = s[8]
    _hp = s[9]
    _seed = s[10]
    _rx = s[12]
    _rz = s[13]
    if (_rock) {
      _voxels = VoxelAsteroid.restore(_seed, s[11])
      refresh_()
    } else {
      _radius = 0.9
    }
  }
}

class Enemies {
  construct new() {
    _foes = []
    _score = 0
    _wave = 1
    _clock = 0
    _timer = 1
  }

  score { _score }
  wave { _wave }
  count { _foes.count }

  spawn_(ship) {
    var foe = Foe.new(Random.integer(0, 99) < 32)
    var z = ship.position.z + Random.range(95, 130)
    foe.hp = foe.rock ? 1 : Math.min(4, 1 + (_wave / 5).floor)
    foe.place(Random.range(-Tuning.boundsX, Tuning.boundsX), Random.range(Tuning.boundsYLow + 0.5, Tuning.boundsYHigh - 0.5), z)
    _foes.add(foe)
  }

  update(dt, ship, bullets, fx) {
    _clock = _clock + dt
    _wave = 1 + (_clock / 15).floor
    _timer = _timer - dt
    if (_timer <= 0) {
      if (_foes.count < Tuning.maxEnemies) spawn_(ship)
      _timer = Math.max(14, 42 - _wave * 2) / 60
    }

    var alive = []
    for (foe in _foes) {
      foe.step(dt, 9)
      if (foe.z < ship.position.z - 8) continue
      if (ship.alive && collides_(foe, ship.position, 0.8)) {
        if (ship.hurt(foe.x < ship.position.x ? -1 : 1, foe.rock ? 2 : 1)) {
          fx.hit()
          Sfx.play("impact")
        }
        Sfx.play("bang")
        fx.explode(foe.position, true)
        continue
      }
      if (shot_(foe, bullets, fx)) alive.add(foe)
    }
    _foes = alive
  }

  collides_(foe, p, r) { (foe.position - p).length < foe.radius + r }

  shot_(foe, bullets, fx) {
    var list = bullets.list
    for (i in 0...list.count) {
      var at = list[i]
      var b = Vec3.new(at.x, at.y, Math.clamp(foe.z, at.z - 4, at.z))
      if (!collides_(foe, b, foe.rock ? 0.25 : 0.35)) continue
      var damage = bullets.damage(i)
      if (foe.rock) {
        var removed = foe.carve(b, 0.35 + 0.1 * damage)
        if (removed == 0) continue
        bullets.kill(i)
        _score = _score + removed * 8
        fx.explode(b, false)
        for (n in 0...Math.min(removed, 4)) fx.debris(b)
        if (foe.voxels.count > 0) {
          Sfx.play("impact")
          return true
        }
        _score = _score + 60
        fx.explode(foe.position, true)
        Sfx.play("bang")
        return false
      }
      bullets.kill(i)
      foe.hp = foe.hp - damage
      fx.explode(b, false)
      if (foe.hp > 0) {
        Sfx.play("impact")
        return true
      }
      _score = _score + 100
      fx.explode(foe.position, false)
      Sfx.play("boom")
      return false
    }
    return true
  }

  draw() {
    for (foe in _foes) foe.draw()
  }

  save() { [_score, _clock, _timer, _foes.map {|f| f.save() }.toList] }

  load(s) {
    _score = s[0]
    _clock = s[1]
    _timer = s[2]
    _wave = 1 + (_clock / 15).floor
    _foes = s[3].map {|d|
      var foe = Foe.new(d[0] == 1)
      foe.load(d)
      return foe
    }.toList
  }
}
