package resource

type DungeonLifetime struct {
	DungeonKey
	Name           string
	Exit           Point
	Flag, Deadline int32
	warned         bool
}

func (a *ActiveDungeons) Register(k DungeonKey, rows DungeonRows, c *DungeonConfig, exit Point, name string, now int32, failed bool) bool {
	if c == nil || exit.Floor > 89999 || !a.Publish(k, rows) {
		return false
	}
	if a.lifetimes == nil {
		a.lifetimes = map[DungeonKey]*DungeonLifetime{}
	}
	entry := &DungeonLifetime{DungeonKey: k, Name: clip(name, 63), Exit: exit, Flag: c.Fields[114]}
	if failed {
		entry.Deadline = now + 1
	} else if c.Fields[4] != 0 {
		entry.Deadline = now + c.Fields[4]
	}
	a.lifetimes[k] = entry
	return true
}

func (a *ActiveDungeons) Lifetime(k DungeonKey) *DungeonLifetime {
	if a == nil {
		return nil
	}
	return a.lifetimes[k]
}

func (a *ActiveDungeons) NextSequence(counter *int32) bool {
	candidate := *counter + 1
	for k := range a.active {
		if k.Sequence == candidate {
			return false
		}
	}
	*counter = candidate
	return true
}

func (a *ActiveDungeons) DueEntries(now int32, warn func(DungeonLifetime)) []*DungeonLifetime {
	var expired []*DungeonLifetime
	for _, k := range a.order {
		e := a.lifetimes[k]
		if e == nil {
			continue
		}
		if a.mines[k] {
			e.Deadline = 1
		}
		if e.Deadline == 0 {
			continue
		}
		if !e.warned && e.Deadline <= now+179 {
			e.warned = true
			if warn != nil {
				warn(*e)
			}
		}
		if e.Deadline < now {
			expired = append(expired, e)
		}
	}
	return expired
}

func (d *Data) DungeonMatches(loc Location, k DungeonKey) bool {
	m := d.Maps[loc]
	return loc.Group == 1 && m != nil && m.DungeonID == k.Config && m.Sequence == k.Sequence
}

func (d *Data) ReleaseDungeon(e *DungeonLifetime, slots *DungeonSlots) bool {
	if e == nil || d.Dungeons.lifetimes[e.DungeonKey] != e {
		return false
	}
	k := e.DungeonKey
	for i := d.BaseNPCCount; i < len(d.NPCs); i++ {
		f := &d.NPCs[i].Fields
		if f[0] == 1 && f[1] == k.Config && f[2] == k.Sequence {
			d.NPCs[i] = NPC{Type: -1}
		}
	}
	for from, to := range d.Warps {
		if d.DungeonMatches(from.Location, k) || d.DungeonMatches(to.Location, k) {
			delete(d.Warps, from)
		}
	}
	for i, r := range d.Encounters {
		if r[2] == 1 && r[0] == k.Config && r[1] == k.Sequence {
			d.Encounters[i] = Encounter{2: -1, 10: -1}
		}
	}
	for i, a := range d.Areas {
		if a.Fields[4] == 1 && a.Fields[3] == k.Sequence {
			d.Areas[i] = Area{Fields: [33]int32{4: -1, 10: -1}}
		}
	}
	for loc := range d.Maps {
		if !d.DungeonMatches(loc, k) {
			continue
		}
		delete(d.Maps, loc)
		if slots != nil && int(loc.Floor) < len(slots.floors) {
			if r := slots.floors[loc.Floor]; r != nil && r.key == k && r.published {
				slots.floors[loc.Floor] = nil
			}
		}
	}
	return d.Dungeons.Release(k)
}
