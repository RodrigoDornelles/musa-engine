import "logic/bars" for Bars
import "logic/match" for Turn
import "config/tuning" for Tuning
import "logic/aim" for Aim
import "models/shape" for Shape
import "models/pin" for Pin
import "config/dimensions" for Dimensions

class Marker {
  static count { 4 }
  static first { 0.85 }
  static spacing { 0.5 }
  static preview { 1.0 }
  static dotSpacing { 0.9 }

  static pointer_() {
    var shape = Shape.new()
    shape.color = Vec4.white
    shape.tri(Vec3.new(-0.08, 0, -0.22), Vec3.new(0, 0, 0), Vec3.new(0.08, 0, -0.22))
    return shape.model()
  }

  static line_() {
    var shape = Shape.new()
    shape.color = Vec4.white
    for (i in 1..5) {
      var z = i * 1.2
      shape.tri(Vec3.new(-0.045, 0, z - 0.3), Vec3.new(0, 0, z), Vec3.new(0.045, 0, z - 0.3))
    }
    return shape.model()
  }

  static chevron_() {
    var shape = Shape.new()
    shape.color = Vec4.white
    var tip = Vec3.new(0, 0, 0.17)
    var notch = Vec3.new(0, 0, 0.02)
    shape.quad(Vec3.new(-0.15, 0, -0.13), Vec3.new(-0.15, 0, 0.02), tip, notch)
    shape.quad(notch, tip, Vec3.new(0.15, 0, 0.02), Vec3.new(0.15, 0, -0.13))
    return shape.model()
  }

  static dot_() {
    var shape = Shape.new()
    shape.color = Vec4.white
    shape.quad(Vec3.new(-0.035, 0, 0), Vec3.new(0, 0, 0.09), Vec3.new(0.035, 0, 0), Vec3.new(0, 0, -0.09))
    return shape.model()
  }

  static build_() {
    __dot = dot_()
    __pointer = pointer_()
    __line = line_()
    __lit = chevron_()
    __dim = chevron_()
  }

  static put_(model, x, y, z, heading, scale) {
    Draw.model(model, Vec3.new(-x, y, z), Vec3.new(0, -heading, 0), Vec3.new(scale, 1, scale))
  }

  static value_(match, step) { step < match.step ? match.locked(step) : match.current }

  static draw(match, color) {
    if (__pointer == null) build_()
    __pointer.tint = color
    __dot.tint = color
    __line.tint = color
    __lit.tint = color
    __dim.tint = Vec4.new(color.x * 0.38, color.y * 0.38, color.z * 0.38, 1)
    var lat = match.lat
    put_(__pointer, lat, 0.006, -0.05, 0, 1)
    var angle = match.state == Turn.position ? 0 : match.angle
    if (match.state == Turn.angle) {
      put_(__line, lat, 0.008, 0, Math.radians(angle), 1)
      trajectory_(lat, angle, 1, 0, 6.6)
    } else if (match.state >= Turn.force) {
      chevrons_(match, lat, angle)
      var spin = match.state == Turn.spin ? (match.current * 100).round / 100 : 0
      if (spin.abs < Tuning.spinDeadZone) spin = 0
      trajectory_(lat, angle, value_(match, 2), spin, 2.9)
    } else {
      trajectory_(lat, angle, 1, 0, 0.9)
    }
  }

  static chevrons_(match, lat, angle) {
    var heading = Math.radians(angle)
    var slope = heading.sin / heading.cos
    var amount = 1 + Bars.unit(2, value_(match, 2)).clamp(0, 1) * (count - 1)
    for (i in 0...count) {
      var z = first + i * spacing
      var x = lat + slope * z
      var lit = (amount - i).clamp(0, 1)
      if (lit < 1) put_(__dim, x, 0.006, z, heading, 1)
      if (lit > 0) put_(__lit, x, 0.009, z, heading, 0.4 + 0.6 * lit)
    }
  }

  static trajectory_(lat, angle, force, spin, from) {
    var end = Pin.spots[0].z * preview
    var z = from
    while (z <= end) {
      var x = Aim.x(lat, angle, force, spin, z)
      var out = x.abs > Dimensions.laneHalf
      if (out) x = x.sign * Dimensions.laneHalf
      Draw.model(__dot, Vec3.new(-x, 0.012, z), Vec3.zero, Vec3.new((1 + z / 12) * (out ? 2.5 : 1), 1, 1 + z / 5))
      if (out) return
      z = z + dotSpacing
    }
  }
}
