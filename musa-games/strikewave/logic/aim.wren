import "config/tuning" for Tuning

class Aim {
  static tick { 1 / 60 }

  static x(lat, angle, force, spin, z) {
    var a = Math.radians(angle)
    var sin = a.sin
    var cos = a.cos
    var x = lat + sin / cos * z
    if (spin != 0 && z > Tuning.spinStart) {
      var tau = (z - Tuning.spinStart) / (force * cos)
      x = x + 0.5 * spin * Tuning.spinPush * 5 / 7 * tau * (tau + tick)
    }
    return x
  }
}
