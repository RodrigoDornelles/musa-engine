class Bank {
  static roll { __roll }
  static room { __room }
  static strikes { __strikes }
  static softStrikes { __softStrikes }
  static few { __few }
  static knocks { __knocks }
  static drop { __drop }
  static gutter { __gutter }
  static pit { __pit }
  static machine { __machine }
  static score { __score }
  static miss { __miss }
  static tick { __tick }
  static confirm { __confirm }
  static cancel { __cancel }

  static setup() {
    __roll = sample_("roll", "roll")
    __roll.loop = true
    __room = loop_({"wave": "noise", "from": 1800, "lowpass": 160, "hold": 4, "volume": 9}, "room")
    __strikes = (1..3).map {|i| sample_("strike%(i)", "crash") }.toList
    __softStrikes = (1..3).map {|i| sample_("strike%(i)_slow", "crash") }.toList
    __few = (1..3).map {|i| sample_("few%(i)", "crash") }.toList
    __knocks = (1..8).map {|i| sample_("knock%(i)", "pins") }.toList
    __drop = Audio.new([
      {"wave": "noise", "from": 4000, "lowpass": 900, "attack": 0.001, "hold": 0.008, "release": 0.03, "volume": 45},
      {"wave": "sine", "from": 125, "to": 48, "attack": 0.002, "hold": 0.04, "release": 0.24, "volume": 55}
    ], "fx")
    __gutter = Audio.new([
      {"wave": "sine", "from": 190, "to": 85, "attack": 0.002, "hold": 0.02, "release": 0.1, "volume": 42},
      {"wave": "noise", "from": 2200, "lowpass": 600, "lowpassTo": 220, "attack": 0.05, "hold": 0.3, "release": 0.35, "volume": 50}
    ], "fx")
    __pit = Audio.new([
      {"wave": "sine", "from": 90, "to": 38, "attack": 0.003, "hold": 0.05, "release": 0.3, "volume": 55},
      {"wave": "noise", "from": 2400, "lowpass": 500, "lowpassTo": 150, "attack": 0.01, "hold": 0.08, "release": 0.4, "volume": 55}
    ], "fx")
    __machine = Audio.new([
      {"wave": "triangle", "from": 190, "to": 120, "attack": 0.001, "hold": 0.015, "release": 0.07, "volume": 32},
      {"wave": "noise", "from": 3000, "lowpass": 700, "attack": 0.001, "hold": 0.005, "release": 0.04, "volume": 24},
      {"wave": "saw", "from": 58, "to": 74, "lowpass": 320, "attack": 0.08, "hold": 0.22, "release": 0.08, "volume": 20},
      {"wave": "triangle", "from": 150, "to": 90, "attack": 0.001, "hold": 0.02, "release": 0.12, "volume": 36},
      {"wave": "noise", "from": 2500, "lowpass": 600, "attack": 0.001, "hold": 0.006, "release": 0.06, "volume": 24}
    ], "fx")
    __score = Audio.new([note_(660, 0.06, 0.03), note_(880, 0.08, 0.2)], "fx")
    __miss = Audio.new([note_(262, 0.12, 0.05), note_(196, 0.16, 0.3)], "fx")
    __tick = Audio.new({"wave": "sine", "from": 700, "attack": 0.002, "hold": 0.006, "release": 0.03, "volume": 14}, "ui")
    __confirm = Audio.new([note_(520, 0.025, 0.02), note_(780, 0.03, 0.09)], "ui")
    __cancel = Audio.new([note_(440, 0.025, 0.02), note_(330, 0.03, 0.09)], "ui")
  }

  static loop_(part, channel) {
    part["attack"] = 0
    part["release"] = 0
    var sound = Audio.new(part, channel)
    sound.loop = true
    return sound
  }

  static note_(frequency, hold, release) {
    return {"wave": "triangle", "from": frequency, "attack": 0.004, "hold": hold, "release": release, "volume": 20}
  }

  static sample_(name, channel) { Audio.new("audio/%(name).wav", channel) }
}
