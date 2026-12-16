import "config/tuning" for Tuning

class Cloud {
  static names { ["NUVEM_0201", "NUVEM_02_1", "NUVEM_1_1", "NUVEM_2_1"] }

  static scatter() {
    var clouds = Scatter.new(11)
    clouds.cell = Tuning.cloudCell
    clouds.density = 0.8
    clouds.altitude(75, 110)
    clouds.shadows(Tuning.cloudShadow, Tuning.cloudShadowRange)
    for (name in names) {
      var cloud = Scheduler.add { Load.model(Tuning.treePack, name, 6) }
      clouds.add(cloud, 1, 1.5, 3.5)
    }
    return clouds
  }
}
