class Shape {
  construct new() {
    _positions = []
    _normals = []
    _colors = []
    _uvs = []
    _indices = []
    _color = Vec4.white
    _span = 1
    _bake = null
    _uv = null
    _wrap = null
    _paint = null
    _shift = null
  }
  paint=(value) { _paint = value }
  shift=(value) { _shift = value }
  lit(a, b, c, d) {
    var up = Vec3.new(0, 1, 0)
    var i = vertex(a, up)
    var j = vertex(b, up)
    var k = vertex(c, up)
    var l = vertex(d, up)
    face(i, j, k)
    face(i, k, l)
  }
  wrap=(value) { _wrap = value }
  uv=(value) { _uv = value }
  bake=(value) { _bake = value }
  sheet(xs, ys, at, n) {
    var first = _positions.count
    for (y in ys) {
      for (x in xs) vertex(at.call(x, y), n)
    }
    var w = xs.count
    for (j in 0...ys.count - 1) {
      for (i in 0...w - 1) {
        var a = first + j * w + i
        face(a, a + w, a + w + 1)
        face(a, a + w + 1, a + 1)
      }
    }
  }
  count { _positions.count }
  color=(value) { _color = value }
  span=(value) { _span = value }

  vertex(p, n) {
    _positions.add(_shift == null ? p : p + _shift)
    _normals.add(n)
    var c = _paint == null ? _color : _paint.call(p)
    if (_bake != null) {
      var k = _bake.call(p)
      c = Vec4.new((c.x * k).min(1), (c.y * k).min(1), (c.z * k).min(1), c.w)
    }
    _colors.add(c)
    _uvs.add(_uv == null ? Vec2.new(p.x / _span + 0.5, 0.5) : _uv.call(p))
    return _positions.count - 1
  }
  face(a, b, c) {
    _indices.add(a)
    _indices.add(b)
    _indices.add(c)
  }
  tri(a, b, c) {
    var n = (b - a).cross(c - a).normalized
    face(vertex(a, n), vertex(b, n), vertex(c, n))
  }
  quad(a, b, c, d) {
    var n = (b - a).cross(c - a).normalized
    var i = vertex(a, n)
    var j = vertex(b, n)
    var k = vertex(c, n)
    var l = vertex(d, n)
    face(i, j, k)
    face(i, k, l)
  }
  top(x0, x1, z0, z1, y) { quad(Vec3.new(x0, y, z0), Vec3.new(x0, y, z1), Vec3.new(x1, y, z1), Vec3.new(x1, y, z0)) }
  front(x0, x1, y0, y1, z) { quad(Vec3.new(x0, y0, z), Vec3.new(x0, y1, z), Vec3.new(x1, y1, z), Vec3.new(x1, y0, z)) }
  side(x, y0, y1, z0, z1, sign) {
    var a = Vec3.new(x, y0, z0)
    var b = Vec3.new(x, y1, z0)
    var c = Vec3.new(x, y1, z1)
    var d = Vec3.new(x, y0, z1)
    if (sign > 0) {
      quad(a, b, c, d)
    } else {
      quad(a, d, c, b)
    }
  }
  model() { Model.mesh(_positions, _indices, _colors, _normals) }
  model(texture) {
    var model = Model.mesh(_positions, _indices, _colors, _normals, _uvs)
    model.texture = texture
    return model
  }

  revolve(profile, segments, colors) { revolve(profile, segments, colors, Vec3.new(0, 1, 0)) }
  revolve(profile, segments, colors, axis) {
    var up = axis.normalized
    var right = up.cross(Vec3.new(0, 0, 1)).normalized
    var back = right.cross(up)
    var faces = []
    for (i in 0...profile.count - 1) {
      var dy = profile[i + 1][0] - profile[i][0]
      var dr = profile[i + 1][1] - profile[i][1]
      var length = Math.sqrt(dy * dy + dr * dr)
      faces.add([dy / length, -dr / length])
    }
    for (i in 0...faces.count) {
      var low = profile[i]
      var high = profile[i + 1]
      var nLow = smooth_(faces, i, i - 1, low)
      var nHigh = smooth_(faces, i, i + 1, high)
      _color = colors.call(i)
      var first = _positions.count
      var columns = _wrap == null ? segments : segments + 1
      for (s in 0...columns) {
        var a = s / segments * Math.tau
        var out = right * Math.cos(a) + back * Math.sin(a)
        vertex(out * low[1] + up * low[0], out * nLow[0] + up * nLow[1])
        if (_wrap != null) _uvs[-1] = Vec2.new(s / segments, low[0] / _wrap + 0.5)
        vertex(out * high[1] + up * high[0], out * nHigh[0] + up * nHigh[1])
        if (_wrap != null) _uvs[-1] = Vec2.new(s / segments, high[0] / _wrap + 0.5)
      }
      for (s in 0...segments) {
        var a = first + s * 2
        var b = first + ((s + 1) % columns) * 2
        if (high[1] > 0) face(a, a + 1, b + 1)
        if (low[1] > 0) face(a, b + 1, b)
      }
    }
  }

  smooth_(faces, own, other, point) {
    var n = faces[own]
    if (point[1] == 0) return [0, n[1] < 0 ? -1 : 1]
    if (other < 0 || other >= faces.count) return n
    var m = faces[other]
    if (n[0] * m[0] + n[1] * m[1] < 0.6) return n
    var x = n[0] + m[0]
    var y = n[1] + m[1]
    var length = Math.sqrt(x * x + y * y)
    return [x / length, y / length]
  }
}
