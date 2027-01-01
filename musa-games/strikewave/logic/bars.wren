import "config/tuning" for Tuning

class Bars {
  static period(step) {
    if (__periods == null) __periods = [120, 108, 84, 96]
    return __periods[step]
  }

  static range_(step) {
    if (__ranges == null) __ranges = [Tuning.latRange, Tuning.angleRange, 0, 1]
    return __ranges[step]
  }

  static value(step, t) {
    var u = (t % period(step)) / period(step)
    if (step == 2) {
      var w = (u + 0.125) % 1
      return Tuning.forceMin + (Tuning.forceMax - Tuning.forceMin) * (w < 0.5 ? 2 * w : 2 - 2 * w)
    }
    var tri = u < 0.25 ? 4 * u : (u < 0.75 ? 2 - 4 * u : 4 * u - 4)
    return tri * range_(step)
  }

  static dead { Tuning.spinDeadZone - 0.005 }

  static lock(step, t) {
    var value = (value(step, t) * 100).round / 100
    if (step == 3 && value.abs < Tuning.spinDeadZone) return 0
    return value
  }

  static unit(step, value) {
    if (step == 2) return (value - Tuning.forceMin) / (Tuning.forceMax - Tuning.forceMin)
    return (value / range_(step) + 1) / 2
  }
}
