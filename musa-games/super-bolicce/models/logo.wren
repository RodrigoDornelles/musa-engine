class Logo {
  static rects { [[30, 50, 260, 10], [30, 60, 10, 30], [280, 60, 10, 30], [50, 70, 20, 20], [80, 70, 20, 20], [110, 70, 10, 20], [150, 70, 10, 20], [170, 70, 40, 10], [220, 70, 50, 10], [170, 80, 10, 10], [220, 80, 10, 10], [260, 80, 10, 10], [30, 100, 10, 50], [50, 100, 10, 30], [70, 100, 10, 20], [90, 100, 10, 30], [110, 100, 10, 30], [150, 100, 10, 30], [170, 100, 40, 10], [220, 100, 50, 10], [280, 100, 10, 50], [200, 110, 10, 20], [220, 110, 10, 20], [260, 110, 10, 20], [120, 120, 30, 10], [170, 120, 30, 10], [40, 140, 240, 10]] }

  static add(shape, center, right, width, color) { add(shape, center, right, width, width * 100 / 260, color) }

  static add(shape, center, right, width, height, color) {
    var scale = width / 260
    var rise = height / 100
    shape.color = color
    for (r in rects) {
      var left = right * ((r[0] - 160) * scale)
      var across = right * (r[2] * scale)
      var top = Vec3.new(0, (100 - r[1]) * rise, 0)
      var down = Vec3.new(0, -r[3] * rise, 0)
      var a = center + left + top + down
      shape.lit(a, a + across, a + across - down, a - down)
    }
  }

  static tube(shape, center, right, normal, width, height) {
    var sx = width / 260
    var sy = height / 100
    var lift = normal * 0.008
    var at = Fn.new {|x, y| center + right * ((x - 160) * sx) + Vec3.new(0, (100 - y) * sy, 0) }
    for (r in rects) {
      shape.color = Vec4.new(0.87, 0.02, 1.0, 1)
      shape.lit(at.call(r[0], r[1]), at.call(r[0] + r[2], r[1]), at.call(r[0] + r[2], r[1] + r[3]), at.call(r[0], r[1] + r[3]))
      var inset = r[2].min(r[3]) * 0.3
      shape.color = Vec4.new(0.95, 0.26, 1.0, 1)
      shape.lit(at.call(r[0] + inset, r[1] + inset) + lift, at.call(r[0] + r[2] - inset, r[1] + inset) + lift, at.call(r[0] + r[2] - inset, r[1] + r[3] - inset) + lift, at.call(r[0] + inset, r[1] + r[3] - inset) + lift)
    }
  }

  static glowTexture {
    if (__glow == null) {
      var w = 128
      var h = 64
      var near = List.filled(w * h, 1000)
      for (r in rects) {
        var x0 = ((r[0] - 30) / 2.5).floor.max(0)
        var x1 = ((r[0] + r[2] + 30) / 2.5).ceil.min(w - 1)
        var y0 = ((r[1] - 50) / 2.5).floor.max(0)
        var y1 = ((r[1] + r[3] + 10) / 2.5).ceil.min(h - 1)
        for (j in y0..y1) {
          var y = 20 + (j + 0.5) * 2.5
          var dy = (r[1] - y).max(y - r[1] - r[3]).max(0)
          for (i in x0..x1) {
            var x = (i + 0.5) * 2.5
            var dx = (r[0] - x).max(x - r[0] - r[2]).max(0)
            var d = (dx * dx + dy * dy).sqrt
            if (d < near[j * w + i]) near[j * w + i] = d
          }
        }
      }
      var colors = []
      for (d in near) {
        var tight = (1 - d / 9).max(0)
        var wide = (1 - d / 30).max(0)
        colors.add(Vec4.new(0.9, 0.05, 1.0, 0.55 * tight * tight + 0.27 * wide * wide))
      }
      __glow = Texture.pixels(w, h, colors)
    }
    return __glow
  }
}
