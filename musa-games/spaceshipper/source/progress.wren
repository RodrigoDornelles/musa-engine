import "source/catalog" for Catalog

class Progress {
  static open() {
    var progress = Progress.new()
    var data = Game.shared["progress"]
    if (data == null) {
      progress.commit()
    } else {
      progress.load(data)
    }
    return progress
  }

  construct new() {
    _credits = 0
    _best = 0
    _loadout = [0, 0, 0, 0, 0, 0]
    _levels = [0, 0, 0, 0]
    _owned = []
    for (slot in 0...Catalog.slotCount) _owned.add([0])
  }

  credits { _credits }
  best { _best }
  loadout { _loadout }
  levels { _levels }
  stats { Catalog.stats(_loadout, _levels) }

  owns(slot, index) { _owned[slot].contains(index) }
  equipped(slot, index) { _loadout[slot] == index }

  buy(slot, index) {
    if (!owns(slot, index)) {
      var price = Catalog.item(slot, index).price
      if (price > _credits) return false
      _credits = _credits - price
      _owned[slot].add(index)
    }
    _loadout[slot] = index
    commit()
    return true
  }

  upgradeCost(index) { Catalog.upgrades[index].cost(_levels[index]) }
  maxed(index) { _levels[index] >= Catalog.upgrades[index].max }

  upgrade(index) {
    if (maxed(index) || upgradeCost(index) > _credits) return false
    _credits = _credits - upgradeCost(index)
    _levels[index] = _levels[index] + 1
    commit()
    return true
  }

  earn(score, wave) {
    var earned = (score / 10).floor + wave * 25
    _credits = _credits + earned
    if (score > _best) _best = score
    commit()
    return earned
  }

  commit() {
    Game.shared["progress"] = save()
  }

  save() { [_credits, _best, _loadout.toList, _levels.toList, _owned.map {|list| list.toList }.toList] }

  load(s) {
    _credits = s[0]
    _best = s[1]
    _loadout = s[2].toList
    _levels = s[3].toList
    _owned = s[4].map {|list| list.toList }.toList
  }
}
