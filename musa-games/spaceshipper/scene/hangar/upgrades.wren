import "scene/hangar/tab" for HangarScene
import "source/hangar" for Hangar

class UpgradesScene is HangarScene {
  construct new() {
    super()
  }

  tab { Hangar.upgradesTab }
}
