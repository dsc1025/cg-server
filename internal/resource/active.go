package resource

import "strings"

type DungeonKey struct{ Config, Sequence int32 }
type DungeonRows struct{ NPC, Encounters []string }

// ActiveDungeons belongs to the game loop. One publication covers both lookups.
type ActiveDungeons struct {
	order  []DungeonKey
	dirty  bool
	limit  int32
	active map[DungeonKey]DungeonRows
	static DungeonRows
}

func newActive(n int32) *ActiveDungeons {
	return &ActiveDungeons{limit: n, active: make(map[DungeonKey]DungeonRows)}
}
func dungeonRow(line string, npc bool) (DungeonKey, bool, bool) {
	n := 3
	if npc {
		n = 5
	}
	f := strings.SplitN(line, "\t", n+1)
	if len(f) < n || strings.HasPrefix(line, "#") {
		return DungeonKey{}, false, false
	}
	if npc {
		return DungeonKey{decimal(f[3]), decimal(f[4])}, decimal(f[2]) == 1, true
	}
	return DungeonKey{decimal(f[0]), decimal(f[1])}, decimal(f[2]) == 1, true
}
func (a *ActiveDungeons) Contains(k DungeonKey) bool { _, ok := a.active[k]; return ok }
func (a *ActiveDungeons) load(raw string, npc bool) {
	size := 1024
	if npc {
		size = 65536
	}
	lines(raw, size, func(line string) {
		k, dynamic, valid := dungeonRow(line, npc)
		if !valid || dynamic && !a.Contains(k) {
			return
		}
		r := a.static
		if dynamic {
			r = a.active[k]
		}
		if npc {
			r.NPC = append(r.NPC, line)
		} else {
			r.Encounters = append(r.Encounters, line)
		}
		if dynamic {
			a.active[k] = r
		} else {
			a.static = r
		}
	})
}
func (a *ActiveDungeons) Publish(k DungeonKey, r DungeonRows) bool {
	if len(a.active) >= int(a.limit) || a.Contains(k) {
		return false
	}
	for _, npc := range []bool{true, false} {
		rows := r.Encounters
		if npc {
			rows = r.NPC
		}
		for _, line := range rows {
			key, dynamic, valid := dungeonRow(line, npc)
			if !valid || !dynamic || key != k {
				return false
			}
		}
	}
	a.active[k] = r.copy()
	a.order = append(a.order, k)
	a.dirty = true
	return true
}
func (r DungeonRows) copy() DungeonRows {
	return DungeonRows{append([]string(nil), r.NPC...), append([]string(nil), r.Encounters...)}
}
func (a *ActiveDungeons) Rows(group int, k DungeonKey) DungeonRows {
	if group == 1 {
		return a.active[k].copy()
	}
	return a.static.copy()
}
func (a *ActiveDungeons) Release(k DungeonKey) bool {
	if !a.Contains(k) {
		return false
	}
	delete(a.active, k)
	for i, key := range a.order {
		if key == k {
			a.order = append(a.order[:i], a.order[i+1:]...)
			break
		}
	}
	a.dirty = true
	return true
}
