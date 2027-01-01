import "models/pin" for Pin
import "models/shape" for Shape
import "models/ball" for Ball
import "models/lane" for Lane
import "models/venue" for Venue
import "models/wood" for Wood
import "models/skins" for Skins
import "models/tv" for Tv
import "models/glow" for Glow
import "models/neon" for Neon
import "config/tuning" for Tuning
import "config/palette" for Palette
import "config/settings" for Settings
import "config/style" for Style

class Models {
  static high { __high }
  static ready { __pins != null }

  static load() { load(Screen.quality == "high") }

  static sync() {
    if (!ready || __high != Settings.detail) {
      load(Settings.detail)
    } else if (__pinStyle != Style.pins && __wanted != Style.pins) {
      restyle_(Style.pins)
    }
  }

  static restyle_(style) {
    __wanted = style
    __ticket = (__ticket == null ? 0 : __ticket) + 1
    var ticket = __ticket
    var high = __high
    Scheduler.add {
      var set = []
      var mirrors = []
      for (i in 0...(style == 0 ? 1 : Skins.variants)) {
        var variant = style == 0 ? null : i
        Scheduler.yield()
        if (ticket != __ticket || Style.pins != style) break
        if (variant != null) Skins.pin(variant)
        Scheduler.yield()
        if (ticket != __ticket || Style.pins != style) break
        set.add(Pin.build(high, variant))
        if (high) {
          Scheduler.yield()
          if (ticket != __ticket || Style.pins != style) break
          mirrors.add(Pin.build(false, variant))
        }
      }
      if (ticket != __ticket || Style.pins != style || set.count != (style == 0 ? 1 : Skins.variants)) {
        for (model in set + mirrors) model.release()
        if (ticket == __ticket) __wanted = null
        return
      }
      for (model in __pins + (__pinMirrors == null ? [] : __pinMirrors)) model.release()
      __pins = set
      __pinMirrors = high ? mirrors : null
      __pinStyle = style
      __wanted = null
      gloss_()
    }
  }

  static gloss_() {
    if (!__high) return
    for (i in 0...__pins.count) {
      __pins[i].specular = __pins.count > 1 ? Skins.gloss(i) : 0.9
      __pinMirrors[i].specular = __pins[i].specular
    }
  }

  static load(high) {
    if (ready) release()
    __high = high
    __pinStyle = Style.pins
    __wanted = null
    __ticket = (__ticket == null ? 0 : __ticket) + 1
    __pins = pinSet_(high)
    __balls = List.filled(Ball.colors * Style.balls, null)
    __ballMirrors = List.filled(Ball.colors * Style.balls, null)
    __holes = Ball.holes(high)
    Scheduler.add { Skins.marble }
    Neon.begin(high)
    __pinMirrors = high ? pinSet_(false) : null
    __lane = Lane.build(high)
    var venue = Venue.build(high)
    __venue = venue[0]
    __lamps = venue[1]
    __tv = Tv.build()
    __halo = high ? Glow.halo() : null
    var glowing = Neon.models()
    __neon = glowing[0]
    __trim = glowing[2]
    __spill = glowing[1]
    __tubes = [Venue.sign(-1, false), Venue.sign(1, false)]
    __cores = [Venue.sign(-1, true), Venue.sign(1, true)]
    __tints = {}
    __signs = high ? [Glow.sign(-1), Glow.sign(1)] : null
    __beams = high && Glow.beamsOn ? [Glow.beam(-1), Glow.beam(1)] : null
    __reflection = high ? Glow.reflection() : null
    __runner = Glow.runner()
    __aura = Glow.aura()
    __lines = []
    __seen = Glow.count
    gloss_()
    __spots = Pin.spots
    __rackShadow = rackShadow_(__spots)
    __racked = false
    __far = false
    __zero = Vec3.zero
    __one = Vec3.one
    __paces = [[48, 8], [8, 11], [2, 16], [1, 23]]
    __turns = List.filled(10, null)
    __spun = List.filled(10, null)
    if (Tuning.haze > 0) emit_()
  }

  static emit_() {
    if (__emit == null) __emit = [Shader.load("shaders/emit.glsl"), Shader.load("shaders/emit_tex.glsl"), Shader.load("shaders/lane.glsl")]
    var flat = [__lamps, __halo, __reflection, __runner, __neon, __spill, __aura, __trim] + __tubes + __cores + (__beams == null ? [] : __beams)
    for (model in flat) {
      if (model != null) model.shader = __emit[0]
    }
    for (model in __tv + (__signs == null ? [] : __signs)) model.shader = __emit[1]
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
    var list = __pins + (__pinMirrors == null ? [] : __pinMirrors) + __tv + [__halo, __reflection, __runner, __lamps, __rackShadow, __neon, __spill, __aura, __trim] + __cores + __balls + __ballMirrors + __tubes + (__signs == null ? [] : __signs) + (__beams == null ? [] : __beams) + [__holes, __venue, __lane["floor"], __lane["boards"], __lane["solid"], __lane["varnish"]]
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
    if (__shade == null) __shade = Shader.load("shaders/emit.glsl")
    model.shader = __shade
    return model
  }

  static tint_(side) {
    var key = Palette.slot(side)
    if (!__tints.containsKey(key)) __tints[key] = [Palette.glow(side), Palette.bright(side, 0.6), Palette.bright(side, 0.45), Palette.bright(side, 0.2)]
    return __tints[key]
  }

  static signSide_ { Tuning.signFollowsPlayer ? Palette.current : 0 }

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
    if (__racked && Settings.effects) Draw.blend(__rackShadow, __zero, __zero, __one)
  }

  static menu(view) {
    Tv.menu(view)
    Tv.draw()
  }

  static screen(result, tick, player, rolls) {
    Tv.paint(result, tick, player, rolls)
    Tv.draw()
  }

  static neon_(time, side) {
    if (__party) return 0.72 + 0.28 * (time * 14 + side * 1.57).sin
    return Glow.flicker(time, side + 2)
  }

  static glow(time, party) {
    __party = party
    var level = Glow.streak.clamp(0, 3)
    if (party && level == 0) level = 1
    var color = tint_(Palette.current)[0]
    var sign = tint_(signSide_)[0]
    if (__spill != null) {
      __spill.tint = Vec4.new(color.x, color.y, color.z, 1)
      Draw.blend(__spill, __zero, __zero, __one)
    }
    if (Settings.effects) aura_(color)
    if (__halo == null) {
      if (level > 0 && Settings.effects) runners_(time, level)
      return
    }
    __halo.tint = Vec4.new(color.x, color.y, color.z, party ? 0.75 + 0.25 * (time * 14).sin : 0.8 + 0.14 * (time * 2.2).sin + 0.06 * (time * 13).sin * (time * 7.9).sin)
    Draw.blend(__halo, __zero, __zero, __one)
    for (i in 0...2) {
      var k = neon_(time, i * 2 - 1)
      __signs[i].tint = Vec4.new(sign.x, sign.y, sign.z, (k * 2 - 1).clamp(0, 1))
      Draw.blend(__signs[i], __zero, __zero, __one)
    }
    runners_(time, level)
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
        beam.tint = party ? tint_(Palette.current)[2] : Vec4.new(1, 1, 1, alpha.min(1))
        Draw.blend(beam, Vec3.new(side * Lane.spotX, 2.86, z), Vec3.new(0, 0, sway), __one)
        seed = seed + 1
      }
    }
  }

  static aura_(color) {
    var pull = Glow.beat * 0.6 + Glow.swell * 0.4
    __aura.tint = Vec4.new(color.x, color.y, color.z, 0.26 - 0.14 * pull)
    for (side in [-1, 1]) Draw.blend(__aura, Vec3.new(side * (Lane.halfWidth + 0.005), 0.006, 0), __zero, Vec3.new(1.3 - 0.6 * pull, 1, 1))
  }

  static runners_(time, level) {
    if (Glow.count != __seen) {
      __seen = Glow.count
      if (__seen % __paces[level][0] == 0) __lines.add([time, Glow.strong])
    }
    var span = Lane.end - Glow.runnerLength
    var speed = __paces[level][1]
    while (__lines.count > 0 && (time - __lines[0][0]) * speed >= span) __lines.removeAt(0)
    var color = tint_(Palette.current)[1]
    for (line in __lines) {
      var z = (time - line[0]) * speed
      if (z < 0 || z >= span) continue
      __runner.tint = Vec4.new(color.x, color.y, color.z, line[1] ? 1 : 0.7)
      Draw.blend(__runner, Vec3.new(0, 0, z), __zero, __one)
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
    var glowing = tint_(Palette.current)[0]
    var k = 0.15 * Glow.beat
    __neon.tint = Vec4.new(glowing.x + (1 - glowing.x) * k, glowing.y + (1 - glowing.y) * k, glowing.z + (1 - glowing.z) * k, 1)
    Draw.model(__neon, __zero)
    if (__trim != null) {
      __trim.tint = tint_(Palette.current)[0]
      Draw.model(__trim, __zero)
    }
    var color = tint_(signSide_)[0]
    var core = tint_(signSide_)[3]
    for (i in 0...2) {
      var k = neon_(Game.time, i * 2 - 1)
      __tubes[i].tint = Vec4.new(color.x * k, color.y * k, color.z * k, 1)
      __cores[i].tint = Vec4.new(core.x * k, core.y * k, core.z * k, 1)
      Draw.model(__tubes[i], __zero)
      Draw.model(__cores[i], __zero)
    }
  }

  static pin(position) { pin(position, Vec3.zero) }
  static pin(position, rotation) { pin(position, rotation, 0) }
  static pin(position, rotation, index) {
    var worn = __pins.count > 1
    var variant = worn ? Skins.variantOf(index) : 0
    if (worn) rotation = turned_(rotation, index)
    if (Tuning.haze > 0) {
      var tint = unfog_(position, Tuning.hazePins)
      __pins[variant].tint = tint
      if (__high) __pinMirrors[variant].tint = tint
    }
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
  static ball_(color, style) {
    var side = Palette.slot(color) % Ball.colors
    var index = side * Style.balls + style
    if (__balls[index] == null) {
      __balls[index] = Ball.build(__high, side, style)
      if (__high) {
        __balls[index].matcap = Wood.matcap
        __ballMirrors[index] = Ball.build(false, side, style)
      }
    }
    return index
  }

  static ball(position, rotation, color) { ball(position, rotation, color, 0) }
  static ball(position, rotation, color, style) {
    var index = ball_(color, style)
    if (__high) reflect_(__ballMirrors[index], position, rotation)
    shadow_(position, Ball.radius * 1.15, 0.75)
    Draw.model(__balls[index], position, rotation, __one)
    Draw.model(__holes, position, rotation, __one)
  }

  static showcase(color, style, turn) {
    var index = ball_(color, style)
    var spin = Vec3.new(0.5, turn, 0)
    var at = Vec3.new(0.98, 1.42, 19.45)
    var size = Vec3.new(2.2, 2.2, 2.2)
    Draw.model(__balls[index], at, spin, size)
    Draw.model(__holes, at, spin, size)
    var variant = __pins.count > 1 ? 1 : 0
    __pins[variant].tint = Vec4.white
    Draw.model(__pins[variant], Vec3.new(-1.1, 1.42, 19.45), Vec3.new(0, turn, 0), Vec3.new(1.9, 1.9, 1.9))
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
    if (Settings.effects && over_(position)) Draw.contact(position, radius, strength, 0)
  }

  static reflect_(model, position, rotation) {
    if (over_(position) && position.y < 0.3) Draw.reflection(model, position, rotation, __one)
  }
}
