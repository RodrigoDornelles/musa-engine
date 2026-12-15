import "tuning" for Tuning

class Sky {
  static keys_ {
    return [
      [0,    0.04, 0.07, 0.16,   0.45, 0.55, 0.85,   0.17, 0.23, 0.42,   0.08, 0.11, 0.17,   10, 70],
      [5,    0.08, 0.11, 0.26,   0.45, 0.55, 0.85,   0.20, 0.24, 0.44,   0.09, 0.11, 0.17,   14, 85],
      [6.3,  0.92, 0.58, 0.46,   1.00, 0.58, 0.30,   0.62, 0.52, 0.62,   0.38, 0.28, 0.2,   30, 150],
      [8.5,  0.58, 0.76, 0.95,   1.00, 0.88, 0.70,   0.40, 0.47, 0.62,   0.30, 0.34, 0.20,   50, 205],
      [15,   0.55, 0.75, 0.95,   0.98, 0.90, 0.74,   0.40, 0.47, 0.62,   0.30, 0.34, 0.20,   50, 205],
      [17.4, 0.96, 0.68, 0.46,   1.00, 0.58, 0.28,   0.62, 0.5, 0.58,   0.4, 0.28, 0.18,   35, 160],
      [18.6, 0.40, 0.27, 0.42,   0.90, 0.45, 0.30,   0.36, 0.32, 0.5,   0.2, 0.16, 0.18,   22, 110],
      [20,   0.07, 0.10, 0.22,   0.45, 0.55, 0.85,   0.18, 0.24, 0.44,   0.08, 0.11, 0.17,   12, 75],
      [24,   0.04, 0.07, 0.16,   0.45, 0.55, 0.85,   0.17, 0.23, 0.42,   0.08, 0.11, 0.17,   10, 70]
    ]
  }

  static hourAt(time) {
    if (Tuning.fixedHour >= 0) return Tuning.fixedHour
    var h = Tuning.dayStart + time * Tuning.timeSpeed * 24 / Tuning.dayLength
    return h - (h / 24).floor * 24
  }

  static blend_(hour) {
    var k = keys_
    var i = 0
    while (i < k.count - 2 && hour >= k[i + 1][0]) i = i + 1
    var a = k[i]
    var b = k[i + 1]
    var t = Math.clamp((hour - a[0]) / (b[0] - a[0]), 0, 1)
    t = t * t * (3 - 2 * t)
    var out = []
    for (n in 1...a.count) out.add(Math.lerp(a[n], b[n], t))
    return out
  }

  static grey_(c, amount) {
    var l = c[0] * 0.3 + c[1] * 0.55 + c[2] * 0.15
    return [Math.lerp(c[0], l, amount), Math.lerp(c[1], l, amount), Math.lerp(c[2], l, amount)]
  }

  static update(time) {
    var hour = hourAt(time)
    var v = blend_(hour)
    var sunUp = hour >= 6 && hour <= 18
    var elevation = 0
    var azimuth = 0
    var fade = 1
    if (sunUp) {
      var d = (hour - 6) / 12
      elevation = Tuning.sunMaxElevation * Math.sin(Math.pi * d)
      azimuth = 110 - d * 220
      fade = Math.clamp(elevation / 8, 0, 1)
    } else {
      var n = hour >= 18 ? (hour - 18) / 12 : (hour + 6) / 12
      elevation = Tuning.moonMaxElevation * Math.sin(Math.pi * n)
      azimuth = -70 + n * 140
      fade = Math.clamp(elevation / 10, 0, 1) * Tuning.moonStrength
    }
    elevation = Math.max(elevation, 3)

    var cloud = Tuning.overcast
    var sky = grey_([v[0], v[1], v[2]], cloud * 0.8)
    var sun = grey_([v[3], v[4], v[5]], cloud * 0.9)
    var amb = grey_([v[6], v[7], v[8]], cloud * 0.7)
    var bounce = grey_([v[9], v[10], v[11]], cloud * 0.6)
    var sunScale = fade * (1 - cloud * 0.65)
    var ambLift = 1 + cloud * 0.25
    var sky_ = Vec3.new(sky[0], sky[1], sky[2])
    var state = {}
    state["hour"] = hour
    state["night"] = !sunUp || elevation < 6
    state["sky"] = Vec4.new(sky[0], sky[1], sky[2], 1)
    state["fogColor"] = sky_
    state["fogStart"] = v[12] * (1 - cloud * 0.3)
    state["fogEnd"] = v[13] * (1 - cloud * 0.3)
    state["direction"] = Sun.direction(azimuth, elevation)
    state["sun"] = Vec3.new(sun[0] * sunScale, sun[1] * sunScale, sun[2] * sunScale)
    state["ambient"] = Vec3.new(amb[0] * ambLift, amb[1] * ambLift, amb[2] * ambLift)
    state["bounce"] = Vec3.new(bounce[0], bounce[1], bounce[2])
    return state
  }

  static apply(state) {
    Draw.clear(state["sky"])
    Draw.fog(state["fogColor"], state["fogStart"], state["fogEnd"])
    Draw.light(state["direction"], state["sun"], state["ambient"])
    Draw.bounce(state["bounce"])
  }
}
