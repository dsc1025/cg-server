package resource

func (d *Data) Walkable(loc Location, x, y int) bool {
	return d.FindMap(loc).Walkable(d.tiles, x, y, -1)
}
func (d *Data) DungeonSequence(loc Location) int32 {
	if m := d.FindMap(loc); m != nil && loc.Group == 1 {
		for i := range d.Dungeon.Configs {
			if d.Dungeon.Configs[i].Fields[0] == m.DungeonID {
				return m.Sequence
			}
		}
	}
	return -1
}

func (d *Data) CanStep(loc Location, x, y, dir int) bool {
	return d.FindMap(loc).Step(d.tiles, x, y, dir)
}
