import "config/tuning" for Tuning

class Bars {
  static period(step) { [120, 108, 84, 96][step] }

  static value(step, t) {
    var u = (t % period(step)) / period(step)
    if (step == 2) {
      var w = (u + 0.125) % 1
      return Tuning.forceMin + (Tuning.forceMax - Tuning.forceMin) * (w < 0.5 ? 2 * w : 2 - 2 * w)
    }
    var tri = u < 0.25 ? 4 * u : (u < 0.75 ? 2 - 4 * u : 4 * u - 4)
    return tri * [Tuning.latRange, Tuning.angleRange, 0, 1][step]
  }

  static lock(step, t) {
    var value = (value(step, t) * 100).round / 100
    if (step == 3 && value.abs < Tuning.spinDeadZone) return 0
    return value
  }

  static unit(step, value) {
    if (step == 2) return (value - Tuning.forceMin) / (Tuning.forceMax - Tuning.forceMin)
    return (value / [Tuning.latRange, Tuning.angleRange, 0, 1][step] + 1) / 2
  }
}
