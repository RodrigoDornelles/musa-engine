class Random {
  foreign static seed(value)
  foreign static unit
  foreign static hash(a, b)
  foreign static range(low, high)
  foreign static integer(low, high)
  foreign static state
  foreign static state=(value)
  foreign static words_(seed)
  foreign static step_(words)
}

class Rng {
  construct new(options) {
    var distribution = options["distribution"] || "uniform"
    if (distribution != "uniform" && distribution != "normal") Audio.warn_("distribution %(distribution) is not supported, using uniform")
    _normal = distribution == "normal"
    _min = options["min"] || 0
    _max = options["max"] || 1
    _mean = options["mean"] || 0
    _stddev = options["stddev"] || 1
    setSeed(options["seed"] || Random.integer(1, 2147483646))
  }
  construct fromSerialized(data) {
    _s = data[0..7]
    _normal = data[8]
    _min = data[9]
    _max = data[10]
    _mean = data[11]
    _stddev = data[12]
  }
  toSerialized() { _s + [_normal, _min, _max, _mean, _stddev] }

  setSeed(value) {
    _s = Random.words_(value)
  }
  unit_ { Random.step_(_s) / 16777216 }
  toNum {
    if (!_normal) return _min + (_max - _min) * unit_
    var sum = -6
    for (i in 0...12) sum = sum + unit_
    return _mean + sum * _stddev
  }
}
