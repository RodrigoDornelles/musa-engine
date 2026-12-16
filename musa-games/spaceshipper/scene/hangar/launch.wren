import "scene/hangar/tab" for HangarScene
import "source/hangar" for Hangar

class LaunchScene is HangarScene {
  construct new() {
    super()
  }

  tab { Hangar.launchTab }
}
