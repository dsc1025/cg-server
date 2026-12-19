package resource

type EncounterArea struct {
	Override89C, Override8A0, Override8A4 int32
	Values                                [2]int32
	Previous, Transition                  int32
}

func (d *Data) activeEncounter(e Encounter) bool {
	if e[2] != 1 {
		return e[2] != -1
	}
	m := d.FindMap(Location{1, uint32(e[3])})
	return m != nil && m.DungeonID == e[0] && m.Sequence == e[1]
}

func (d *Data) EncounterAt(loc Location, x, y int) (int, bool) {
	m := d.FindMap(loc)
	if m == nil || x < 0 || y < 0 || x >= m.Width || y >= m.Height {
		return -1, false
	}
	if m.Encounters != nil {
		idx := int(m.Encounters[y*m.Width+x])
		if idx >= len(d.Encounters) || !d.activeEncounter(d.Encounters[idx]) {
			return -1, true
		}
		return idx, true
	}
	selected := -1
	for i, e := range d.Encounters {
		if int(e[2]) != loc.Group || uint32(e[3]) != loc.Floor || !d.activeEncounter(e) {
			continue
		}
		left, right := int(min(e[4], e[6])), int(max(e[4], e[6]))
		top, bottom := int(min(e[5], e[7])), int(max(e[5], e[7]))
		if x < left || x > right || y < top || y > bottom || m.Extension != nil && (x == right || y == bottom) {
			continue
		}
		if selected > 0 && e[11] <= d.Encounters[selected][11] {
			continue
		}
		selected = i
	}
	return selected, true
}
func (a *EncounterArea) Update(d *Data, kind int32, loc Location, x, y int) bool {
	if kind != 1 {
		return false
	}
	index, ok := d.EncounterAt(loc, x, y)
	if !ok {
		return false
	}
	var first, second int32
	if index >= 0 {
		e := d.Encounters[index]
		first, second = e[8], e[9]
		if a.Override8A0 > 0 {
			first = a.Override8A0
			if a.Override8A4 > 0 && a.Override89C < 1 {
				second = first
			}
		}
	}
	a.Values = [2]int32{min(100, max(0, first)), min(100, max(0, second))}
	a.Previous, a.Transition = a.Values[0], 0
	return true
}
func (d *Data) EncounterIndex(id int32) int {
	for i, e := range d.Encounters {
		if e[0] == id && d.activeEncounter(e) {
			return i
		}
	}
	return -1
}
func (d *Data) SpecialEncounter(kind int, r Random) (int, bool) {
	if r == nil {
		return -1, false
	}
	n := r(1, 100)
	if n < 1 || n > 100 {
		return -1, false
	}
	id := int32(613)
	if kind == 1 {
		if n <= 99 {
			id = 611
		}
	} else if n <= 90 {
		id = 612
	}
	return d.EncounterIndex(id), true
}

type EncounterFormation struct {
	Formation
	Next              int
	Level, LevelRange int32
}

func (d *Data) RollEncounter(index int, has func(int32) bool, r Random, positions [10]int) (EncounterFormation, bool) {
	var out EncounterFormation
	if index < 0 || index >= len(d.Encounters) || d.Enemies == nil || has == nil || r == nil {
		return out, false
	}
	e := d.Encounters[index]
	if !d.activeEncounter(e) || e[10] < 1 || e[10] > 10 {
		return out, false
	}
	n := r(1, 100)
	if n < 1 || n > 100 {
		return out, false
	}
	out.Next = -1
	if int32(n) <= e[13] && e[12] != -1 {
		out.Next = d.EncounterIndex(e[12])
	}
	out.Level, out.LevelRange = e[34], e[35]
	var ok bool
	out.Formation, ok = d.Enemies.Formation(e, has, r, positions)
	return out, ok
}
