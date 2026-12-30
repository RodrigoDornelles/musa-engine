import "source/space" for MenuScene
import "source/ship" for ShipMesh
import "source/catalog" for Catalog
import "source/sfx" for Sfx
import "source/ui" for Ui

class HangarScene is MenuScene {
  construct new() {
    super()
  }

  tabs_ { ["HULL", "WINGS", "ENGINE", "CANNON", "NOSE", "COLOR", "UPGRADES"] }
  upgrading_ { _tab == Catalog.slotCount }
  rows_ { upgrading_ ? Catalog.upgrades.count : Catalog.items(_tab).count }

  setup() {
    super.setup()
    open_(0)
  }

  open_(tab) {
    _tab = tab
    _row = upgrading_ ? 0 : progress.loadout[tab]
  }

  axis_(minus, plus) { (Input.pressed(0, plus) ? 1 : 0) - (Input.pressed(0, minus) ? 1 : 0) }

  update(dt) {
    super.update(dt)
    if (Input.pressed(0, Button.start)) return Scene.goTo("scene/gameplay.wren:GameplayScene")
    if (Input.pressed(0, Button.b)) return Scene.goTo("scene/title.wren:TitleScene")
    var side = axis_(Button.left, Button.right) + axis_(Button.l, Button.r)
    var down = axis_(Button.up, Button.down)
    if (side != 0) open_((_tab + side + tabs_.count) % tabs_.count)
    if (down != 0) _row = (_row + down + rows_) % rows_
    if (side != 0 || down != 0) Sfx.play("blip")
    if (Input.pressed(0, Button.a)) {
      var bought = upgrading_ ? progress.upgrade(_row) : progress.buy(_tab, _row)
      Sfx.play(bought ? "pickup" : "deny")
    }
  }

  entry_(row) {
    if (upgrading_) {
      var upgrade = Catalog.upgrades[row]
      var name = "%(upgrade.name)  %(progress.levels[row])/%(upgrade.max)"
      if (progress.maxed(row)) return [name, "MAX", Ui.green]
      return price_(name, progress.upgradeCost(row))
    }
    var item = Catalog.item(_tab, row)
    if (progress.equipped(_tab, row)) return [item.name, "EQUIPPED", Ui.green]
    if (progress.owns(_tab, row)) return [item.name, "OWNED", Ui.cyan]
    return price_(item.name, item.price)
  }

  price_(name, price) { [name, "%(price)c", price <= progress.credits ? Ui.yellow : Ui.red] }

  draw() {
    super.draw()
    var loadout = progress.loadout.toList
    if (!upgrading_) loadout[_tab] = _row
    ShipMesh.show(loadout, -2.4, 0.4, 1.3, clock)
    var x = 40
    for (i in 0...tabs_.count) {
      Ui.text(tabs_[i], x, 30, 24, i == _tab ? Ui.yellow : Ui.dim)
      x = x + 40 + tabs_[i].count * 16
    }
    for (row in 0...rows_) {
      var entry = entry_(row)
      var y = 130 + row * 48
      Ui.text((row == _row ? "> " : "   ") + entry[0], 40, y, 28, row == _row ? Ui.white : Ui.dim)
      Ui.text(entry[1], 420, y, 28, entry[2])
    }
    var stats = Catalog.stats(loadout, progress.levels)
    Ui.text("HULL %(stats["lives"])    DAMAGE %(stats["damage"])    SHOTS %(stats["bullets"])", 40, 540, 24, Ui.white)
    Ui.text("FIRE %((600 / stats["cooldown"]).round / 10)/s    SPEED %((stats["speed"] * 100).round)\%", 40, 576, 24, Ui.white)
    Ui.right("CREDITS %(progress.credits)", 40, 80, 28, Ui.cyan)
    Ui.text("L/R tab    A buy or equip    B back    START launch", 40, 660, 20, Ui.dim)
  }

  save() { [super.save(), _tab, _row] }

  load(state) {
    super.load(state[0])
    _tab = state[1]
    _row = state[2]
  }
}
