package resource

func (w *DungeonWorkers) publishInstance(d *Data, b *DungeonBuild, floors []GeneratedFloor, now int32) bool {
	if d.Dungeons != b.active || len(floors) == 0 {
		return false
	}
	var keys []DungeonKey
	rollback := func() bool {
		for _, k := range keys {
			d.ReleaseDungeon(d.Dungeons.lifetimes[k], w.Slots)
		}
		return false
	}
	exit := b.exit
	var template Point
	for i := range floors {
		f := &floors[i]
		if f.selected != nil {
			template.Floor = ^uint32(0)
			if len(d.Dungeons.active)+2 <= int(d.Dungeons.limit) {
				if key, pos, ok := w.publishMine(d, b, *f.selected, now); ok {
					keys = append(keys, key)
					template = pos
				}
			}
		}
		if b.config.Fields[94] == 0 {
			continue
		}
		boss := i == len(floors)-1
		if !boss {
			if b.config.Fields[95] > 3 || i != len(floors)-2 {
				continue
			}
			exit = Point{Location{1, f.Map.ID}, 2, 5}
			if b.config.Fields[95] != 1 && b.config.Fields[95] != 3 {
				continue
			}
		}
		destination := b.exit
		if boss {
			destination = exit
		}
		n, ok := d.fixedNPC(&b.config, f.Map, boss, destination, template)
		if !ok {
			return rollback()
		}
		f.npcs = append(f.npcs, n)
	}
	if !w.publish(d, b, floors, now) {
		return rollback()
	}
	keys = append(keys, b.key)
	if w.Spawn != nil && !w.Spawn(keys, now) {
		return rollback()
	}
	return true
}

func (w *DungeonWorkers) publishMine(d *Data, b *DungeonBuild, t DungeonTemplate, now int32) (DungeonKey, Point, bool) {
	var zero DungeonKey
	src, ok := d.dungeonSource(770014)
	if !ok || !d.Dungeons.NextSequence(&w.sequence) || w.sequence == -1 {
		return zero, Point{}, false
	}
	k := DungeonKey{Sequence: w.sequence}
	r := w.Slots.Reserve(k)
	if r == nil {
		return zero, Point{}, false
	}
	defer w.Slots.Cancel(r)
	floor, ok := t.Generate(d, r.ID, k.Sequence, b.config.Fields[114], b.exit)
	if !ok {
		return zero, Point{}, false
	}
	n, ok := src.dungeonClone(floor.Map, int32(t.X+1), int32(t.Y+1), 5)
	if !ok {
		return zero, Point{}, false
	}
	n.Argument = floor.Argument
	var npcs []NPC
	for _, link := range floor.Warps {
		if _, exists := d.Warps[link.From]; exists {
			return zero, Point{}, false
		}
		npcs = append(npcs, dungeonWarpNPC(k, link.From, link.To, link.SourceImage, link.SourceFlag))
	}
	npcs = append(npcs, n)
	var rows DungeonRows
	for _, def := range npcs {
		rows.NPC = append(rows.NPC, def.dungeonRow())
	}
	if !d.Dungeons.Register(k, rows, &b.config, b.exit, d.Messages[int32(854+t.Family)], now, false) {
		return zero, Point{}, false
	}
	if !w.Slots.Publish(d, r, floor.Map) {
		d.Dungeons.Release(k)
		return zero, Point{}, false
	}
	if d.Warps == nil {
		d.Warps = map[Point]Point{}
	}
	for _, link := range floor.Warps {
		d.Warps[link.From] = link.To
	}
	d.addDungeonNPCs(npcs)
	for i := range d.Areas {
		if len(floor.Areas) == 0 {
			break
		}
		if d.Areas[i].Fields[4] == -1 {
			d.Areas[i] = floor.Areas[0]
			floor.Areas = floor.Areas[1:]
		}
	}
	d.Areas = append(d.Areas, floor.Areas...)
	return k, floor.Warps[0].From, true
}
