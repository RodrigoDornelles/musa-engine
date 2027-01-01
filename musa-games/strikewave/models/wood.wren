class Wood {
  static planks {
    if (__planks == null) {
      var colors = []
      for (i in 0...256) {
        var at = i / 256 * 13
        var plank = at.floor
        var tone = (plank % 2 == 0 ? 1.0 : 0.88) + 0.06 * (noise_(plank + 40) - 0.5)
        var inside = at - plank
        if (inside < 0.1) tone = tone * 0.6
        tone = tone * (0.93 + 0.14 * noise_(i))
        colors.add(Vec4.new(Math.min(1, 0.69 * tone), Math.min(1, 0.565 * tone), Math.min(1, 0.43 * tone), 1))
      }
      __planks = Texture.pixels(256, 1, colors)
    }
    return __planks
  }

  static room { __room == true }
  static room=(value) { __room = value }

  static matcap { room ? roomMatcap_ : plainMatcap_ }

  static roomMatcap_ {
    if (__roomMatcap == null) {
      var colors = []
      for (y in 0...64) {
        for (x in 0...64) {
          var nx = (x + 0.5) / 32 - 1
          var ny = 1 - (y + 0.5) / 32
          var bent = ny + 0.16 * nx * nx
          var dx = nx + 0.35
          var dy = ny - 0.45
          var spot = Math.max(0, 1 - Math.sqrt(dx * dx + dy * dy) / 0.16)
          var glint = spot * spot * 0.35
          var lamp = band_(bent, 0.66, 0.06) * band_(((nx + 2) * 3.2).floor % 2, 0, 0.5) * 0.3 + band_(bent, 0.45, 0.035) * band_(((nx + 2) * 6).floor % 2, 1, 0.5) * 0.16
          var glass = band_(bent, 0.14, 0.11) * (((nx + 2) * 4.5).floor % 3 == 0 ? 0.03 : 0.11)
          var cyan = band_(bent, -0.08, 0.04) * 0.2
          var pink = band_(bent, -0.24, 0.035) * 0.15
          var floor = Math.clamp((-0.4 - bent) * 1.8, 0, 1) * 0.11
          var fade = Math.clamp((1 - Math.sqrt(nx * nx + ny * ny)) * 5, 0.25, 1)
          var r = glint * 0.6 + (lamp + glass * 0.6 + cyan * 0.2 + pink + floor) * fade
          var g = glint * 0.8 + (lamp * 0.9 + glass * 0.8 + cyan * 0.9 + pink * 0.25 + floor * 0.6) * fade
          var b = glint + (lamp * 0.72 + glass * 1.2 + cyan + pink * 0.65 + floor * 0.3) * fade
          colors.add(Vec4.new(r.min(1), g.min(1), b.min(1), 1))
        }
      }
      __roomMatcap = Texture.pixels(64, 64, colors)
    }
    return __roomMatcap
  }

  static band_(value, center, half) { Math.clamp((half - (value - center).abs) / half * 2, 0, 1) }

  static plainMatcap_ {
    if (__matcap == null) {
      var colors = []
      for (y in 0...32) {
        for (x in 0...32) {
          var nx = (x + 0.5) / 16 - 1
          var ny = 1 - (y + 0.5) / 16
          var dx = nx + 0.35
          var dy = ny - 0.45
          var spot = Math.max(0, 1 - Math.sqrt(dx * dx + dy * dy) / 0.22)
          var glint = spot * spot * 0.45
          var low = Math.clamp(0.5 - ny, 0, 1)
          var rim = Math.clamp((Math.sqrt(nx * nx + ny * ny) - 0.65) / 0.35, 0, 1) * (0.08 + 0.14 * low * low * (3 - 2 * low)) * 0.6
          colors.add(Vec4.new(glint + rim * 0.8, glint + rim * 0.75, glint + rim * 0.85, 1))
        }
      }
      __matcap = Texture.pixels(32, 32, colors)
    }
    return __matcap
  }

  static noise_(i) {
    var v = Math.sin(i * 12.9898) * 437.585
    return v - v.floor
  }
}
