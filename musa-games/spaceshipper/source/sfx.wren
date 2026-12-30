class Sfx {
  static make_(wave, from, to, attack, hold, release, volume, channel) {
    return Audio.new({"wave": wave, "from": from, "to": to, "attack": attack, "hold": hold, "release": release, "volume": volume}, channel)
  }

  static sounds_ {
    if (__sounds != null) return __sounds
    Audio.setChannel("sfx", "limit", 10)
    __on = {}
    __pitch = Math.random({"min": 0.88, "max": 1.12, "seed": 1})
    __sounds = {
      "laser": [make_("square", 1600, 280, 0.002, 0.02, 0.16, 14, "sfx")],
      "boom": [make_("noise", 4000, 300, 0.002, 0.02, 0.3, 30, "sfx")],
      "bang": [make_("noise", 2600, 120, 0.002, 0.05, 0.7, 45, "sfx")],
      "death": [make_("noise", 1600, 60, 0.002, 0.15, 1.1, 50, "sfx"), make_("sine", 160, 45, 0.002, 0.15, 1.1, 60, "sfx")],
      "impact": [make_("noise", 1900, 300, 0.001, 0.01, 0.11, 35, "sfx")],
      "pickup": [make_("sine", 600, 1450, 0.005, 0.02, 0.14, 35, "sfx")],
      "blip": [make_("triangle", 800, 800, 0.002, 0.01, 0.05, 30, "sfx")],
      "deny": [make_("square", 220, 120, 0.002, 0.05, 0.1, 18, "sfx")],
      "boost": [make_("sine", 330, 950, 0.08, 0.02, 0.2, 25, "sfx")],
      "thrust": [make_("noise", 900, 900, 0, 1, 0, 9, "engine")],
      "fire": [make_("noise", 350, 350, 0, 1, 0, 14, "engine")]
    }
    for (name in ["thrust", "fire"]) __sounds[name][0].loop = true
    return __sounds
  }

  static play(name) {
    var sounds = sounds_[name]
    var pitch = __pitch.toNum
    for (sound in sounds) sound.play(100, 0, pitch)
  }

  static loop(name, wanted) {
    var sound = sounds_[name][0]
    if ((__on[name] == true) == wanted) return false
    __on[name] = wanted
    if (wanted) {
      sound.play()
    } else {
      sound.stop()
    }
    return wanted
  }

  static quiet() {
    loop("thrust", false)
    loop("fire", false)
  }
}
