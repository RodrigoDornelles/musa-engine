import "config/tuning" for Tuning

class Tree {
  static catalog { [["Group6", 3], ["Componen12", 3], ["skp5771_1", 2], ["skp665F1", 1], ["skp3703_1", 1], ["skpC133_1", 1]] }

  static load(entry, color) {
    return Scheduler.add {
      var model = Load.model(Tuning.treePack, entry[0], Tuning.treeHeight)
      model.paintBrown(Tuning.trunkColor)
      model.paintLeaves(color)
      model.facet()
      model.shade(Tuning.treeShade)
      return model
    }
  }

  static scatter() {
    var park = Scatter.new(7)
    park.cell = Tuning.treeCell
    park.density = Tuning.treeDensity
    park.layer = Layer.a
    park.impostors = true
    park.spacing = Tuning.treeSpacing
    park.bands = Tuning.treeBands
    park.tightness = Tuning.treeTightness
    park.trunk = Tuning.trunkHeight
    park.thin(Tuning.coreWidth, Tuning.coreKeep)
    park.flat(Tuning.flatBand, Tuning.flatAngle)
    park.shadows(Tuning.treeShadow, Tuning.treeShadowRange)
    var leaf = 0
    for (entry in catalog) {
      var color = Tuning.leafColors[leaf]
      leaf = leaf + 1
      park.add(load(entry, color), entry[1], Tuning.treeSizeMin, Tuning.treeSizeMax)
    }
    park.clearing(Vec3.zero, Tuning.treeClearance)
    park.lods(0, Tuning.treeNear)
    return park
  }
}
