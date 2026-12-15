import "catalog" for Catalog
import "ship" for ShipMesh
import "ui" for Ui

class Hangar {
  static none { 0 }
  static launch { 1 }
  static back { 2 }
  static upgradesTab { 6 }
  static launchTab { 7 }
  static tabCount { 8 }
  static gold { Vec4.new(1, 0.82, 0.2, 1) }
  static green { Vec4.new(0.35, 0.9, 0.45, 1) }
  static red { Vec4.new(0.95, 0.3, 0.25, 1) }
  static grey { Vec4.new(0.35, 0.37, 0.42, 1) }
  static bright { Vec4.new(0.95, 0.97, 1, 1) }

  construct new() {
    _cache = {}
    _tab = Hangar.launchTab
    _sel = 0
    _focus = 0
    _time = 0
    _note = 0
    _noteTime = 0
  }

  tab { _tab }
  sel { _sel }
  focus { _focus }

  count_(tab) {
    if (tab < Catalog.slotCount) return Catalog.items(tab).count
    return tab == Hangar.upgradesTab ? Catalog.upgrades.count : 1
  }

  enter(progress) {
    _tab = Hangar.launchTab
    _sel = 0
    _focus = 0
    _note = 0
    _time = 0
  }

  goto_(tab, progress) {
    _tab = (tab + Hangar.tabCount) % Hangar.tabCount
    _sel = _tab < Catalog.slotCount ? progress.loadout[_tab] : 0
    _focus = 0
  }

  update(dt, progress) {
    tick(dt)
    if (_noteTime > 0) _noteTime = _noteTime - dt
    var up = Input.pressed(0, Button.up)
    var down = Input.pressed(0, Button.down)
    var left = Input.pressed(0, Button.left)
    var right = Input.pressed(0, Button.right)
    var ok = Input.pressed(0, Button.a)
    if (_focus == 0) {
      if (left) goto_(_tab - 1, progress)
      if (right) goto_(_tab + 1, progress)
      if (Input.pressed(0, Button.b)) return Hangar.back
      if (_tab == Hangar.launchTab) {
        if (ok) return Hangar.launch
      } else if (ok || down) {
        _focus = 1
      }
      return Hangar.none
    }
    if (left) _sel = Math.max(0, _sel - 1)
    if (right) _sel = Math.min(count_(_tab) - 1, _sel + 1)
    if (up || Input.pressed(0, Button.b)) {
      _focus = 0
      _sel = _tab < Catalog.slotCount ? progress.loadout[_tab] : 0
    } else if (ok) {
      var done = _tab == Hangar.upgradesTab ? progress.upgrade(_sel) : progress.buy(_tab, _sel)
      _note = done ? 1 : -1
      _noteTime = 0.4
    }
    return Hangar.none
  }

  tick(dt) { _time = _time + dt }

  showcase(progress, y, size) {
    drawModels_(ship_(progress.loadout), 0, y, Vec3.new(-0.3, _time * 0.9, 0), Vec3.new(size, size, size), Vec4.white)
  }

  preview(progress) {
    var loadout = progress.loadout.toList
    if (_tab < Catalog.slotCount) loadout[_tab] = _sel
    return loadout
  }

  centered_(boxes) {
    if (boxes.count == 0) return boxes
    var lo = [1000, 1000, 1000]
    var hi = [-1000, -1000, -1000]
    for (box in boxes) {
      for (i in 0...3) {
        lo[i] = Math.min(lo[i], box[i] - box[i + 3] / 2)
        hi[i] = Math.max(hi[i], box[i] + box[i + 3] / 2)
      }
    }
    return boxes.map {|b| [b[0] - (lo[0] + hi[0]) / 2, b[1] - (lo[1] + hi[1]) / 2, b[2] - (lo[2] + hi[2]) / 2, b[3], b[4], b[5], b[6], 0] }.toList
  }

  models_(key, boxes, color) {
    if (!_cache.containsKey(key)) {
      _cache[key] = [ShipMesh.build(boxes, 0, 0, false, color.primary), ShipMesh.build(boxes, 0, 0, true, color.accent)]
    }
    return _cache[key]
  }

  ship_(loadout) {
    var key = 0
    for (v in loadout) key = key * 8 + v
    return models_(key, Catalog.boxes(loadout), Catalog.color(loadout))
  }

  part_(slot, index, loadout) {
    var key = 1000000 + (slot * 8 + index) * 8 + loadout[5]
    return models_(key, centered_(Catalog.item(slot, index).boxes), Catalog.color(loadout))
  }

  drawModels_(models, x, y, rotation, size, tint) {
    for (m in models) if (m != null) Ui.model(m, x, y, 0, rotation, size, tint)
  }

  draw(progress) {
    var spin = Vec3.new(-0.3, _time * 0.9, 0)
    var loadout = preview(progress)
    drawModels_(ship_(loadout), 0, 1.2, spin, Vec3.new(1, 1, 1), Vec4.white)
    drawStats_(progress, loadout)
    drawTabs_(progress)
    drawItems_(progress)
    drawCredits_(progress)
  }

  drawStats_(progress, loadout) {
    var now = progress.stats
    var next = Catalog.stats(loadout, progress.levels)
    var rows = [
      [(14 - now["cooldown"]) / 11, (14 - next["cooldown"]) / 11],
      [now["bullets"] / 6, next["bullets"] / 6],
      [now["damage"] / 7, next["damage"] / 7],
      [now["lives"] / 10, next["lives"] / 10],
      [now["speed"] / 1.6, next["speed"] / 1.6]
    ]
    var tints = [Vec3.new(1, 0.62, 0.18), Vec3.new(0.35, 0.85, 1), Vec3.new(1, 0.3, 0.3), Vec3.new(0.4, 0.95, 0.5), Vec3.new(0.85, 0.5, 1)]
    for (i in 0...rows.count) {
      var y = 2.6 - i * 0.6
      var a = Math.clamp(rows[i][0], 0.02, 1)
      var b = Math.clamp(rows[i][1], 0.02, 1)
      Ui.block(-6.4, y, 0.2, Vec3.new(3.2, 0.34, 0.1), Vec4.new(0.1, 0.12, 0.16, 1))
      Ui.block(-8 + a * 1.6, y, 0.1, Vec3.new(a * 3.2, 0.14, 0.1), Hangar.grey)
      var tint = b > a ? Hangar.green : (b < a ? Hangar.red : Vec4.new(tints[i].x, tints[i].y, tints[i].z, 1))
      Ui.block(-8 + b * 1.6, y, 0, Vec3.new(b * 3.2, 0.26, 0.1), tint)
      Ui.block(-8.55, y, 0, Vec3.new(0.3, 0.3, 0.3), Vec4.new(tints[i].x, tints[i].y, tints[i].z, 1))
    }
  }

  tabIcon_(tab, progress, x, y, active) {
    var tint = active ? Vec4.white : Vec4.new(0.5, 0.52, 0.58, 1)
    var spin = Vec3.new(-0.4, active ? _time * 1.6 : 0.6, 0)
    var size = active ? 0.5 : 0.36
    if (tab < Catalog.slotCount - 1) {
      var loadout = progress.loadout
      drawModels_(part_(tab, loadout[tab], loadout), x, y, spin, Vec3.new(size, size, size), tint)
    } else if (tab == 5) {
      var color = Catalog.color(progress.loadout)
      Ui.block(x, y, 0, Vec3.new(0.5, 0.5, 0.3) * (size * 2), color.primary * tint)
      Ui.block(x + 0.2, y - 0.2, -0.2, Vec3.new(0.25, 0.25, 0.2) * (size * 2), color.accent * tint)
    } else if (tab == Hangar.upgradesTab) {
      for (i in 0...3) Ui.block(x + (i - 1) * 0.28, y - 0.2 + i * 0.1, 0, Vec3.new(0.2, 0.3 + i * 0.2, 0.2), Vec4.new(1, 0.62, 0.18, 1) * tint)
    } else {
      Ui.arrow(x, y - 0.25, 0.22 * (active ? 1.3 : 1), Hangar.green * tint)
    }
    if (active) Ui.block(x, y - 0.55, 0, Vec3.new(0.7, 0.08, 0.08), _focus == 0 ? Hangar.bright : Hangar.grey)
  }

  drawTabs_(progress) {
    for (tab in 0...Hangar.tabCount) tabIcon_(tab, progress, (tab - 3.5) * 1.55, 4.1, tab == _tab)
  }

  affordable_(progress, tab, index) {
    if (tab == Hangar.upgradesTab) return !progress.maxed(index) && progress.upgradeCost(index) <= progress.credits
    return progress.owns(tab, index) || Catalog.item(tab, index).price <= progress.credits
  }

  drawItems_(progress) {
    if (_tab == Hangar.launchTab) {
      var pulse = 1 + Math.sin(_time * 6) * 0.15
      Ui.arrow(0, -1.2, 0.5 * pulse, Hangar.green)
      return
    }
    var n = count_(_tab)
    var loadout = progress.loadout
    for (i in 0...n) {
      var x = (i - (n - 1) / 2) * 2.4
      var active = i == _sel
      var lift = active ? Math.sin(_time * 5) * 0.08 : 0
      if (_tab == Hangar.upgradesTab) {
        drawUpgrade_(progress, i, x, active)
      } else {
        drawItem_(progress, i, x, lift, active, loadout)
      }
      if (active && _focus == 1) Ui.frame(x, -0.9, 2, 1.6, 0.07, Hangar.bright)
      drawMarker_(progress, i, x)
    }
  }

  drawItem_(progress, i, x, lift, active, loadout) {
    var dim = affordable_(progress, _tab, i) ? Vec4.white : Vec4.new(0.4, 0.4, 0.4, 1)
    if (_tab == 5) {
      var color = Catalog.item(5, i)
      Ui.block(x, -0.9 + lift, 0, Vec3.new(0.8, 0.8, 0.3), color.primary * dim)
      Ui.block(x + 0.25, -1.15 + lift, -0.2, Vec3.new(0.4, 0.4, 0.2), color.accent * dim)
      return
    }
    var spin = Vec3.new(-0.4, active ? _time * 1.4 : 0.5, 0)
    var size = _tab == 0 ? 0.55 : 0.8
    var models = part_(_tab, i, loadout)
    if (models[0] == null && models[1] == null) {
      Ui.block(x, -0.9, 0, Vec3.new(0.5, 0.1, 0.1), dim * Hangar.grey)
      return
    }
    drawModels_(models, x, -0.9 + lift, spin, Vec3.new(size, size, size), dim)
  }

  drawUpgrade_(progress, i, x, active) {
    var up = Catalog.upgrades[i]
    var tint = Vec4.new(up.tint.x, up.tint.y, up.tint.z, 1)
    for (p in 0...up.max) {
      var lit = p < progress.levels[i]
      Ui.block(x, -1.55 + p * 0.32, 0, Vec3.new(0.9, 0.22, 0.2), lit ? tint : Vec4.new(0.18, 0.2, 0.25, 1))
    }
  }

  drawMarker_(progress, i, x) {
    if (_tab == Hangar.upgradesTab) {
      if (progress.maxed(i)) {
        Ui.block(x, -2.1, 0, Vec3.new(0.5, 0.2, 0.2), Hangar.gold)
      } else {
        var cost = progress.upgradeCost(i)
        Ui.number(cost, x, -2.0, 0.09, cost <= progress.credits ? Hangar.gold : Hangar.red)
      }
      return
    }
    if (progress.equipped(_tab, i)) {
      Ui.block(x, -2.1, 0, Vec3.new(0.6, 0.2, 0.2), Hangar.gold)
    } else if (progress.owns(_tab, i)) {
      Ui.block(x, -2.1, 0, Vec3.new(0.3, 0.2, 0.2), Hangar.green)
    } else {
      var price = Catalog.item(_tab, i).price
      Ui.number(price, x, -2.0, 0.09, price <= progress.credits ? Hangar.gold : Hangar.red)
    }
  }

  drawCredits_(progress) {
    Ui.block(6.1, 2.9, 0, Vec3.new(0.45, 0.45, 0.2), Hangar.gold)
    Ui.number(progress.credits, 7.0, 3.1 - 0.0, 0.14, Hangar.gold)
    if (_noteTime > 0) Ui.block(6.5, 2.2, 0, Vec3.new(0.5, 0.2, 0.2), _note > 0 ? Hangar.green : Hangar.red)
    if (_tab < Hangar.launchTab) {
      var fraction = 1
      if (_tab == Hangar.upgradesTab) {
        fraction = progress.maxed(_sel) ? 1 : progress.credits / progress.upgradeCost(_sel)
      } else if (!progress.owns(_tab, _sel)) {
        var price = Catalog.item(_tab, _sel).price
        fraction = progress.credits / price
      }
      Draw.bar(fraction)
    }
  }

  save() { [_tab, _sel, _time, _note, _noteTime, _focus] }

  load(s) {
    _tab = s[0]
    _sel = s[1]
    _time = s[2]
    _note = s[3]
    _noteTime = s[4]
    _focus = s[5]
  }
}
