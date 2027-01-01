class Flight {
  static ticks { 50 }

  construct new(position, target, fov) { init_(position, target, fov, Flight.ticks) }
  construct new(position, target, fov, length) { init_(position, target, fov, length) }

  init_(position, target, fov, length) {
    _length = length
    var now = Camera.state
    _from = [Vec3.new(now[0], now[1], now[2]), Vec3.new(now[3], now[4], now[5]), Camera.fov]
    _to = [position, target, fov]
    _t = 0
  }

  done { _t >= _length }

  step() {
    _t = _t + 1
    var k = (_t / _length).min(1)
    var ease = k * k * (3 - 2 * k)
    Camera.fov = _from[2] + (_to[2] - _from[2]) * ease
    Camera.position = _from[0].lerp(_to[0], ease)
    Camera.lookAt(_from[1].lerp(_to[1], ease))
  }
}
