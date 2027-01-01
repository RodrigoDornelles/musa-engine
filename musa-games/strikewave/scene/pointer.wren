import "models/tv" for Tv

class Pointer {
  static moved { Input.mouseMoved }
  static click { Input.mousePressed(MouseButton.left) }
  static back { Input.mousePressed(MouseButton.right) }
  static wheel { Input.mouseWheel }
  static x { Input.mouseX / Screen.width }
  static y { Input.mouseY / Screen.height }

  static canvas() {
    var s = Camera.state
    var eye = Vec3.new(s[0], s[1], s[2])
    var ahead = (Vec3.new(s[3], s[4], s[5]) - eye).normalized
    var right = ahead.cross(Vec3.up).normalized
    var up = right.cross(ahead)
    var half = Math.radians(s[6]) / 2
    var spread = half.sin / half.cos
    var ray = ahead + right * ((x * 2 - 1) * spread * Screen.width / Screen.height) + up * ((1 - y * 2) * spread)
    if (ray.z <= 0) return null
    var hit = eye + ray * ((Tv.z - eye.z) / ray.z)
    return [(Tv.halfWidth - hit.x) / (Tv.halfWidth * 2) * Tv.width, (Tv.top - hit.y) / (Tv.top - Tv.bottom) * Tv.height]
  }

  static over(rects) {
    var at = canvas()
    if (at == null) return null
    for (i in 0...rects.count) {
      var r = rects[i]
      if (at[0] >= r[0] && at[0] < r[0] + r[2] && at[1] >= r[1] - 2 && at[1] < r[1] + r[3] + 2) return i
    }
    return null
  }

  static pill() { over([Tv.pillAt(0), Tv.pillAt(1)]) }
}
