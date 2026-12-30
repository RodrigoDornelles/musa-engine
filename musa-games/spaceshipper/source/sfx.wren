class Sfx {
  static sounds_ {
    if (__sounds != null) return __sounds
    Audio.setChannel("sfx", "limit", 10)
    __on = {}
    __pitch = Math.random({"min": 0.88, "max": 1.12, "seed": 1})
    __sounds = {
      "laser": [Audio.new({
        "wave": "square", "from": 1600, "to": 280,
        "attack": 0.002, "hold": 0.02, "release": 0.16, "volume": 14
      })],
      "boom": [Audio.new({
        "wave": "noise", "from": 4000, "to": 300,
        "attack": 0.002, "hold": 0.02, "release": 0.3, "volume": 30
      })],
      "bang": [Audio.new({
        "wave": "noise", "from": 2600, "to": 120,
        "attack": 0.002, "hold": 0.05, "release": 0.7, "volume": 45
      })],
      "death": [
        Audio.new({
          "wave": "noise", "from": 1600, "to": 60,
          "attack": 0.002, "hold": 0.15, "release": 1.1, "volume": 50
        }),
        Audio.new({
          "wave": "sine", "from": 160, "to": 45,
          "attack": 0.002, "hold": 0.15, "release": 1.1, "volume": 60
        })
      ],
      "impact": [Audio.new({
        "wave": "noise", "from": 1900, "to": 300,
        "attack": 0.001, "hold": 0.01, "release": 0.11, "volume": 35
      })],
      "pickup": [Audio.new([
        {"wave": "triangle", "from": 660, "hold": 0.05, "release": 0.02, "volume": 35},
        {"wave": "triangle", "from": 990, "hold": 0.05, "release": 0.02, "volume": 35},
        {"wave": "triangle", "from": 1320, "hold": 0.06, "release": 0.16, "volume": 35}
      ])],
      "blip": [Audio.new({
        "wave": "triangle", "from": 800,
        "attack": 0.002, "hold": 0.01, "release": 0.05, "volume": 30
      })],
      "deny": [Audio.new([
        {"from": 220, "hold": 0.07, "release": 0.02, "volume": 18},
        {"from": 150, "hold": 0.1, "release": 0.06, "volume": 18}
      ])],
      "boost": [Audio.new({
        "wave": "sine", "from": 330, "to": 950,
        "attack": 0.08, "hold": 0.02, "release": 0.2, "volume": 25
      })],
      "thrust": [Audio.new({
        "wave": "noise", "from": 900, "lowpass": 900,
        "attack": 0, "hold": 1, "release": 0, "volume": 12, "loop": true
      }, "engine")],
      "fire": [Audio.new({
        "wave": "noise", "from": 350,
        "attack": 0, "hold": 1, "release": 0, "volume": 14, "loop": true
      }, "engine")]
    }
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
