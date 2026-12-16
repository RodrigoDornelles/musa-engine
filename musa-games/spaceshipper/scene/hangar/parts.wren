import "scene/hangar/tab" for HangarScene

class PartsScene is HangarScene {
  construct new() {
    super()
  }

  tab { params.containsKey("slot") ? params["slot"] : 0 }
}
