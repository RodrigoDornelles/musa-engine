class Item {
  construct new(name, price, mod, boxes) {
    _name = name
    _price = price
    _mod = mod
    _boxes = boxes
    _primary = Vec4.white
    _accent = Vec4.white
  }

  construct color(name, price, primary, accent) {
    _name = name
    _price = price
    _mod = {}
    _boxes = []
    _primary = primary
    _accent = accent
  }

  name { _name }
  price { _price }
  mod { _mod }
  boxes { _boxes }
  primary { _primary }
  accent { _accent }
}

class Upgrade {
  construct new(name, max, cost, tint) {
    _name = name
    _max = max
    _cost = cost
    _tint = tint
  }

  name { _name }
  max { _max }
  tint { _tint }
  cost(level) { _cost + level * 35 }
}

var Ships = [
  Item.new("Scout", 0, {"cooldown": 8, "bullets": 1, "spread": 0, "damage": 1, "lives": 3, "speed": 1}, [
    [0, 0, 0, 0.5, 0.28, 1.6, false, 0],
    [0, 0.14, 0.32, 0.24, 0.14, 0.5, true, 0],
    [-0.66, 0.14, -0.35, 0.07, 0.4, 0.42, false, 2],
    [0.66, 0.14, -0.35, 0.07, 0.4, 0.42, false, 2],
    [0, 0.28, -0.72, 0.07, 0.5, 0.4, false, -1]
  ]),
  Item.new("Raptor", 120, {"cooldown": 6, "bullets": 1, "spread": 0, "damage": 1, "lives": 2, "speed": 1.15}, [
    [0, 0, 0, 0.42, 0.22, 1.5, false, 0],
    [0, 0.12, 0.28, 0.2, 0.12, 0.45, true, 0],
    [0, 0.22, -0.65, 0.06, 0.45, 0.35, false, -1]
  ]),
  Item.new("Titan", 200, {"cooldown": 10, "bullets": 1, "spread": 0, "damage": 2, "lives": 5, "speed": 0.82}, [
    [0, 0, 0, 0.62, 0.34, 1.75, false, 0],
    [0, 0.16, 0.35, 0.28, 0.16, 0.55, true, 0],
    [-0.72, 0.12, -0.2, 0.08, 0.35, 0.5, false, 2],
    [0.72, 0.12, -0.2, 0.08, 0.35, 0.5, false, 2]
  ])
]

var Wings = [
  Item.new("Std Wings", 0, {}, [
    [-0.5, 0, -0.08, 0.8, 0.06, 0.55, false, 3],
    [0.5, 0, -0.08, 0.8, 0.06, 0.55, false, 3],
    [-1.15, 0, -0.12, 0.5, 0.06, 0.5, false, 2],
    [1.15, 0, -0.12, 0.5, 0.06, 0.5, false, 2],
    [-1.65, 0, -0.15, 0.5, 0.1, 0.45, true, 1],
    [1.65, 0, -0.15, 0.5, 0.1, 0.45, true, 1]
  ]),
  Item.new("Wide Wings", 80, {"speed": -0.05, "lives": 1}, [
    [-0.65, 0, -0.03, 1, 0.05, 0.5, false, 3],
    [0.65, 0, -0.03, 1, 0.05, 0.5, false, 3],
    [-1.5, 0, -0.07, 0.7, 0.05, 0.55, false, 2],
    [1.5, 0, -0.07, 0.7, 0.05, 0.55, false, 2],
    [-2.15, 0, -0.1, 0.6, 0.06, 0.4, true, 1],
    [2.15, 0, -0.1, 0.6, 0.06, 0.4, true, 1]
  ]),
  Item.new("Dart Wings", 65, {"speed": 0.12, "cooldown": -1}, [
    [-0.4, 0, -0.15, 0.6, 0.04, 0.6, false, 3],
    [0.4, 0, -0.15, 0.6, 0.04, 0.6, false, 3],
    [-0.9, 0, -0.2, 0.4, 0.04, 0.6, false, 2],
    [0.9, 0, -0.2, 0.4, 0.04, 0.6, false, 2],
    [-1.3, 0, -0.25, 0.4, 0.05, 0.5, true, 1],
    [1.3, 0, -0.25, 0.4, 0.05, 0.5, true, 1]
  ])
]

var Engines = [
  Item.new("Std Engine", 0, {}, [[0, 0, -0.86, 0.34, 0.22, 0.2, false, 0]]),
  Item.new("Turbo", 90, {"speed": 0.18, "cooldown": -2}, [[0, 0, -0.95, 0.42, 0.28, 0.28, true, 0]]),
  Item.new("Heavy", 70, {"lives": 1, "speed": -0.08}, [[0, 0, -0.88, 0.48, 0.3, 0.32, false, 0]])
]

var Cannons = [
  Item.new("Pulse Laser", 0, {}, []),
  Item.new("Twin Mount", 100, {"bullets": 1, "spread": 0.35}, [
    [-0.35, -0.05, 0.5, 0.12, 0.12, 0.35, true, 3],
    [0.35, -0.05, 0.5, 0.12, 0.12, 0.35, true, 3]
  ]),
  Item.new("Rail Gun", 110, {"damage": 1, "cooldown": 2}, [[0, -0.08, 0.65, 0.18, 0.14, 0.55, true, 0]])
]

var Noses = [
  Item.new("Std Nose", 0, {}, [
    [0, 0, 1, 0.3, 0.18, 0.55, false, 0],
    [0, -0.02, 1.35, 0.14, 0.1, 0.3, true, 0]
  ]),
  Item.new("Probe Nose", 55, {"damage": 1}, [
    [0, 0, 1.15, 0.22, 0.14, 0.75, false, 0],
    [0, 0, 1.55, 0.08, 0.08, 0.35, true, 0]
  ]),
  Item.new("Blunt Nose", 45, {"lives": 1}, [[0, 0, 0.95, 0.38, 0.22, 0.5, false, 0]])
]

var Colors = [
  Item.color("Arwing", 0, Vec4.new(0.72, 0.76, 0.86, 1), Vec4.new(0.35, 0.78, 0.98, 1)),
  Item.color("Crimson", 40, Vec4.new(0.82, 0.22, 0.18, 1), Vec4.new(1, 0.45, 0.15, 1)),
  Item.color("Jade", 40, Vec4.new(0.22, 0.72, 0.48, 1), Vec4.new(0.55, 1, 0.72, 1)),
  Item.color("Void", 55, Vec4.new(0.28, 0.26, 0.38, 1), Vec4.new(0.72, 0.35, 0.95, 1)),
  Item.color("Gold", 80, Vec4.new(0.85, 0.72, 0.22, 1), Vec4.new(1, 0.92, 0.45, 1))
]

var Upgrades = [
  Upgrade.new("Fire Rate", 5, 45, Vec3.new(1, 0.62, 0.18)),
  Upgrade.new("Multi-Shot", 3, 70, Vec3.new(0.35, 0.85, 1)),
  Upgrade.new("Damage", 4, 55, Vec3.new(1, 0.3, 0.3)),
  Upgrade.new("Hull", 3, 60, Vec3.new(0.4, 0.95, 0.5))
]

class Catalog {
  static slots { [Ships, Wings, Engines, Cannons, Noses, Colors] }
  static slotCount { 6 }
  static partSlots { 5 }
  static items(slot) { slots[slot] }
  static item(slot, index) { slots[slot][index] }
  static upgrades { Upgrades }
  static color(loadout) { Colors[loadout[5]] }

  static boxes(loadout) {
    var out = []
    for (slot in 0...partSlots) out.addAll(item(slot, loadout[slot]).boxes)
    return out
  }

  static stats(loadout, levels) {
    var s = {}
    for (entry in item(0, loadout[0]).mod) s[entry.key] = entry.value
    for (slot in 1...partSlots) {
      for (entry in item(slot, loadout[slot]).mod) s[entry.key] = s[entry.key] + entry.value
    }
    s["cooldown"] = Math.max(3, s["cooldown"] - levels[0])
    s["bullets"] = s["bullets"] + levels[1]
    if (levels[1] > 0 && s["bullets"] > 1) s["spread"] = Math.max(s["spread"], 0.22 + levels[1] * 0.14)
    s["damage"] = Math.max(1, s["damage"] + levels[2])
    s["lives"] = Math.max(1, s["lives"] + levels[3])
    s["speed"] = Math.max(0.5, s["speed"])
    s["cooldown"] = Math.max(3, s["cooldown"])
    s["bullets"] = Math.max(1, s["bullets"])
    return s
  }
}
