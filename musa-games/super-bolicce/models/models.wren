import "models/pin" for Pin
import "models/shape" for Shape
import "models/ball" for Ball
import "models/lane" for Lane
import "models/venue" for Venue
import "models/marks" for Marks
import "models/wood" for Wood
import "models/skins" for Skins
import "models/tv" for Tv
import "models/glow" for Glow
import "config/tuning" for Tuning

class Models {
  static high { __high }
  static ready { __pins != null }

  static load() { load(Screen.quality == "high") }

  static load(high) {
    if (ready) release()
    __high = high
    __pins = pinSet_(high)
    __balls = List.filled(Ball.colors, null)
    __ballMirrors = List.filled(Ball.colors, null)
    __holes = Ball.holes(high)
    __pinMirrors = high ? pinSet_(false) : null
    __lane = Lane.build(high)
    var venue = Venue.build(high)
    __venue = venue[0]
    __lamps = venue[1]
    __marks = Marks.build()
    __tv = Tv.build()
    __halo = high ? Glow.halo() : null
    __tubes = [Venue.sign(-1), Venue.sign(1)]
    __signs = high ? [Glow.sign(-1), Glow.sign(1)] : null
    __beams = high && Glow.beamsOn ? [Glow.beam(-1), Glow.beam(1)] : null
    __reflection = high ? Glow.reflection() : null
    __runner = Glow.runner()
    __spark = high ? Glow.spark() : null
    __heads = []
    if (high) {
      for (i in 0...__pins.count) {
        __pins[i].specular = Skins.pinOn ? Skins.gloss(i) : 0.9
        __pinMirrors[i].specular = __pins[i].specular
      }
    }
    __spots = Pin.spots
    __rackShadow = rackShadow_(__spots)
    __racked = false
    __far = false
    __zero = Vec3.zero
    __one = Vec3.one
    __head = Vec3.new(0, 0.11, -0.07)
    __beamParty = Vec4.new(1, 0.45, 1, 1)
    __paces = [[1, 8, 40], [2, 11, 8], [3, 16, 0], [5, 23, 0]]
    __turns = List.filled(10, null)
    __spun = List.filled(10, null)
    if (Tuning.haze > 0) emit_()
  }

  static emit_() {
    if (__emit == null) __emit = [Shader.load("shaders/emit.glsl"), Shader.load("shaders/emit_tex.glsl"), Shader.load("shaders/lane.glsl")]
    var flat = [__lamps, __halo, __reflection, __runner] + __tubes + (__beams == null ? [] : __beams)
    for (model in flat) {
      if (model != null) model.shader = __emit[0]
    }
    for (model in [__tv] + (__signs == null ? [] : __signs)) model.shader = __emit[1]
    if (__spark != null) __spark.shader = __emit[0]
    __lane["floor"].shader = __emit[2].set("u_haze", Tuning.hazeLane)
  }

  static pinSet_(high) {
    if (!Skins.pinOn) return [Pin.build(high)]
    var set = []
    for (i in 0...Skins.variants) set.add(Pin.build(high, i))
    return set
  }

  static release() {
    if (!ready) return
    var list = __pins + (__pinMirrors == null ? [] : __pinMirrors) + [__tv, __halo, __reflection, __runner, __lamps, __spark, __rackShadow] + __balls + __ballMirrors + __tubes + (__signs == null ? [] : __signs) + (__beams == null ? [] : __beams) + [__holes, __venue, __lane["floor"], __lane["boards"], __lane["solid"], __lane["varnish"], __marks["position"], __marks["aim"], __marks["quad"]]
    for (model in list) {
      if (model != null) model.release()
    }
    __pins = null
  }

  static rackShadow_(spots) {
    var shape = Shape.new()
    var up = Vec3.new(0, 1, 0)
    var rings = [[0.4, 1], [0.7, 0.55], [1, 0]]
    var radius = Pin.radius * 1.6
    var solid = Vec4.new(0, 0, 0, 0.75)
    for (spot in spots) {
      shape.color = solid
      var middle = shape.vertex(Vec3.new(spot.x, 0.014, spot.z), up)
      var first = shape.count
      for (i in 0...12) {
        var a = i / 12 * Math.tau
        for (ring in rings) {
          shape.color = Vec4.new(0, 0, 0, solid.w * ring[1])
          shape.vertex(Vec3.new(spot.x + Math.cos(a) * radius * ring[0], 0.014, spot.z + Math.sin(a) * radius * ring[0]), up)
        }
      }
      for (i in 0...12) {
        var p = first + i * 3
        var q = first + ((i + 1) % 12) * 3
        for (tri in [[middle, p, q], [p, p + 1, q + 1], [p, q + 1, q], [p + 1, p + 2, q + 2], [p + 1, q + 2, q + 1]]) shape.face(tri[0], tri[2], tri[1])
      }
    }
    var model = shape.model()
    model.shader = Shader.load("shaders/emit.glsl")
    return model
  }

  static deck(pins, far) {
    __far = far
    __racked = pins.count == __spots.count
    var i = 0
    while (__racked && i < pins.count) {
      var pin = pins[i]
      var p = pin.position
      __racked = pin.mask != 0 && (p.x - __spots[i].x).abs < 0.002 && (p.z - __spots[i].z).abs < 0.002 && pin.up.y > 0.999
      i = i + 1
    }
    if (__racked) Draw.blend(__rackShadow, __zero, __zero, __one)
  }

  static screen(result, tick, player, rolls) {
    Tv.paint(result, tick, player, rolls)
    Draw.model(__tv, __zero)
  }

  static neon_(time, side) {
    if (__party) return 0.72 + 0.28 * (time * 14 + side * 1.57).sin
    return Glow.flicker(time, side + 2)
  }

  static glow(time, party) {
    __party = party
    var level = Glow.streak.clamp(0, 3)
    if (party && level == 0) level = 1
    if (__halo == null) {
      if (level > 0) runners_(time, level)
      return
    }
    __halo.tint = Vec4.new(1, 1, 1, party ? 0.75 + 0.25 * (time * 14).sin : 0.8 + 0.14 * (time * 2.2).sin + 0.06 * (time * 13).sin * (time * 7.9).sin)
    Draw.blend(__halo, __zero, __zero, __one)
    for (i in 0...2) {
      var k = neon_(time, i * 2 - 1)
      __signs[i].tint = Vec4.new(1, 1, 1, (k * 2 - 1).clamp(0, 1))
      Draw.blend(__signs[i], __zero, __zero, __one)
    }
    runners_(time, level)
    sparks_(time)
    if (__beams == null) return
    __reflection.tint = Vec4.new(1, 1, 1, 0.85 + 0.15 * (time * 1.7).sin)
    Draw.blend(__reflection, __zero, __zero, __one)
    var seed = 0
    for (z in Lane.spotZ) {
      for (i in 0...2) {
        var side = i * 2 - 1
        var beam = __beams[i]
        var alpha = Glow.flicker(time * 0.8, seed + 4) * (0.86 + 0.14 * (time * (0.7 + seed * 0.23) + seed * 2).sin)
        var sway = party ? 0.09 * (time * 3 + seed * 1.6).sin : 0.035 * (time * 0.45 + seed * 2.1).sin
        beam.tint = party ? __beamParty : Vec4.new(1, 1, 1, alpha.min(1))
        Draw.blend(beam, Vec3.new(side * Lane.spotX, 2.86, z), Vec3.new(0, 0, sway), __one)
        seed = seed + 1
      }
    }
  }

  static sparks_(time) {
    if (__spark == null) return
    for (i in 0...2) twinkle_(time * 1.3 + i * 0.5, i * 5, __heads, 0.17)
    for (i in 0...3) twinkle_(time * 0.7 + i * 0.37, i * 3, Glow.sparkPoints, 0.2)
  }

  static twinkle_(phase, seed, points, size) {
    var local = phase - phase.floor
    if (local > 0.55 || points.count == 0) return
    var k = (local / 0.55 * Num.pi).sin
    var at = points[(phase.floor * 7 + seed) % points.count]
    Draw.blend(__spark, at, Vec3.new(0, 0, local * 0.8), Vec3.new(size * k, size * k, 1))
  }

  static runners_(time, level) {
    var pace = __paces[level]
    var span = Lane.end - Glow.runnerLength
    var period = span + pace[2]
    for (i in 0...pace[0]) {
      var z = (time * pace[1] + i * period / pace[0]) % period
      if (z < span) Draw.blend(__runner, Vec3.new(0, 0, z), __zero, __one)
    }
  }

  static scenery() {
    Draw.model(__lane["solid"], __zero)
    if (__lane["varnish"] != null) Draw.model(__lane["varnish"], __zero)
    Draw.model(__lane["boards"], __zero)
    if (__high) {
      Draw.blend(__lane["floor"], __zero, __zero, __one)
    } else {
      Draw.model(__lane["floor"], __zero)
    }
    Draw.model(__venue, __zero)
    if (__lamps != null) Draw.model(__lamps, __zero)
    __view = null
    __heads.clear()
    for (i in 0...2) {
      var k = neon_(Game.time, i * 2 - 1)
      __tubes[i].tint = Vec4.new(k, k, k, 1)
      Draw.model(__tubes[i], __zero)
    }
  }

  static pin(position) { pin(position, Vec3.zero) }
  static pin(position, rotation) { pin(position, rotation, 0) }
  static pin(position, rotation, index) {
    var variant = Skins.pinOn ? Skins.variantOf(index) : 0
    if (Skins.pinOn) rotation = turned_(rotation, index)
    if (Tuning.haze > 0) {
      var tint = unfog_(position, Tuning.hazePins)
      __pins[variant].tint = tint
      if (__high) __pinMirrors[variant].tint = tint
    }
    if (__high && position.y > 0.17) __heads.add(position + __head)
    if (__high) reflect_(__pinMirrors[variant], position, rotation)
    if (!__racked) shadow_(position, Pin.radius * 1.6, 0.75)
    Draw.model(__far && __high ? __pinMirrors[variant] : __pins[variant], position, rotation, __one)
  }

  static turned_(r, index) {
    var last = __turns[index]
    if (last == null || last.x != r.x || last.y != r.y || last.z != r.z) {
      __turns[index] = r
      __spun[index] = spun_(r, Skins.spinOf(index))
    }
    return __spun[index]
  }

  static spun_(r, spin) {
    var sa = r.y.sin
    var ca = r.y.cos
    var sb = r.x.sin
    var cb = r.x.cos
    var sc = r.z.sin
    var cc = r.z.cos
    var st = spin.sin
    var ct = spin.cos
    var m00 = ca * cc + sa * sb * sc
    var m02 = sa * cb
    var m10 = cb * sc
    var m12 = -sb
    var m20 = ca * sb * sc - sa * cc
    var m22 = ca * cb
    var up = m10 * st + m12 * ct
    if (up.abs > 0.999) return Vec3.new((-up).clamp(-1, 1).asin, (-(m20 * ct - m22 * st)).atan(m00 * ct - m02 * st), 0)
    return Vec3.new((-up).asin, (m00 * st + m02 * ct).atan(m20 * st + m22 * ct), (m10 * ct - m12 * st).atan(cb * cc))
  }

  static ball(position) { ball(position, Vec3.zero) }
  static ball(position, rotation) { ball(position, rotation, 0) }
  static ball(position, rotation, color) {
    var index = color % Ball.colors
    if (__balls[index] == null) {
      __balls[index] = Ball.build(__high, index)
      if (__high) {
        __balls[index].matcap = Wood.matcap
        __ballMirrors[index] = Ball.build(false, index)
      }
    }
    if (__high) reflect_(__ballMirrors[index], position, rotation)
    shadow_(position, Ball.radius * 1.15, 0.75)
    Draw.model(__balls[index], position, rotation, __one)
    Draw.model(__holes, position, rotation, __one)
  }

  static unfog_(position, keep) {
    if (__view == null) {
      var s = Camera.state
      var eye = Vec3.new(s[0], s[1], s[2])
      __view = [eye, (Vec3.new(s[3], s[4], s[5]) - eye).normalized]
    }
    var range = Tuning.hazeRanges[Tuning.haze]
    var f = (((position - __view[0]).dot(__view[1]) - range[0]) / (range[1] - range[0])).clamp(0, 0.9)
    var k = (1 - f * keep) / (1 - f)
    return Vec4.new(k, k, k, 1)
  }

  static over_(position) { position.y >= 0 && position.x.abs <= Lane.halfWidth && position.z >= 0 && position.z <= Lane.end }

  static shadow_(position, radius, strength) {
    if (over_(position)) Draw.contact(position, radius, strength, 0)
  }

  static reflect_(model, position, rotation) {
    if (over_(position) && position.y < 0.3) Draw.reflection(model, position, rotation, __one)
  }

  static positionMark(lat) { Draw.model(__marks["position"], Vec3.new(-lat, 0.006, -0.05)) }

  static aimLine(lat, degrees) { Draw.model(__marks["aim"], Vec3.new(-lat, 0.008, 0), Vec3.new(0, -Math.radians(degrees), 0), __one) }

  static meter(center, width, height, value) { meter(center, width, height, value, 0.5, 0) }

  static meter(center, width, height, value, sweet, sweetSize) {
    bar_(center, width + height * 0.3, height * 1.3, 0, Vec4.new(0.03, 0.03, 0.05, 1))
    bar_(center, width, height, 0.002, Vec4.new(0.25, 0.27, 0.36, 1))
    if (sweetSize > 0) bar_(center + Vec3.new((0.5 - sweet) * width, 0, 0), sweetSize * width, height, 0.004, Vec4.new(0.2, 0.8, 0.3, 1))
    bar_(center + Vec3.new((0.5 - Math.clamp(value, 0, 1)) * width, 0, 0), height * 0.35, height * 1.7, 0.006, Vec4.new(1.0, 0.9, 0.2, 1))
  }

  static bar_(center, width, height, lift, tint) {
    var quad = __marks["quad"]
    quad.tint = tint
    Draw.model(quad, Vec3.new(center.x, center.y, center.z - lift), __zero, Vec3.new(width, height, 1))
  }
}
