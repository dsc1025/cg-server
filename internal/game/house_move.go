package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

type houseMove struct {
	object   Handle[Object]
	from, to Cell
}
type houseMigration struct {
	layout houseLayout
	moves  []houseMove
	moved  int
}

type houseLayout struct {
	items [20]Cell
	pets  [5]Cell
}

func (w *World) housePet(h Handle[Object], key string) *character.Pet {
	g := w.ground[h]
	if g == nil || g.mail != nil || !w.GroundActive(h) {
		return nil
	}
	pet := g.login.Pets[0]
	if pet == nil || pet.Fields[0] != 3 || pet.Fields[56] != 0 || pet.Text[3] != "" && pet.Text[3] != key || w.Objects.Appearance(h).Pet != pet {
		return nil
	}
	return pet
}

func (w *World) planHouseMove(m *houseMigration, p *Presence, l *character.Login, source, target int32) bool {
	from, ok := w.HouseInstance(source, p.Actor.Number())
	if !ok {
		return false
	}
	to, ok := w.HouseInstance(target, p.Actor.Number())
	if !ok || to.Floor == from.Floor || !w.Objects.contains(to) || w.HouseSaving(from) || w.HouseSaving(to) {
		return false
	}
	items, pets := len(l.House), len(l.HousePets)
	for i, slot := range w.Objects.slots.entries {
		o := slot.value
		if o == nil || o.Fields[2] != 3 || o.Fields[5] != from.Floor && o.Fields[5] != to.Floor {
			continue
		}
		h, ok := w.Objects.ByNumber(i + w.Objects.slots.base)
		if !ok {
			return false
		}
		if o.Fields[0] == 2 {
			if !w.GroundActive(h) {
				return false
			}
			items++
		} else if o.Fields[0] == 1 && w.housePet(h, l.State.CDKey) != nil {
			pets++
		} else {
			continue
		}
		if o.Fields[5] == from.Floor {
			m.moves = append(m.moves, houseMove{object: h, from: o.Cell()})
		}
	}
	return items <= 20 && pets <= 5 && w.planHouseLayout(&m.layout, to, l, m.moves, w.houseRoom(target)[1] != 0)
}

func (w *World) planHouseLayout(layout *houseLayout, door Cell, l *character.Login, moves []houseMove, reset bool) bool {
	if len(moves)+len(l.House)+len(l.HousePets) == 0 {
		return true
	}
	loc := resource.Location{Group: 3, Floor: uint32(door.Floor)}
	floor := w.Objects.data.FindMap(loc)
	if floor == nil || !w.Objects.contains(door) {
		return false
	}
	// A walkable tile behind a wall may still be unreachable from the door.
	queue := []Cell{door}
	seen := map[Cell]bool{door: true}
	load := make(map[Cell]int)
	var spots []Cell
	for i := 0; i < len(queue); i++ {
		c := queue[i]
		for _, d := range [4][2]int32{{0, -1}, {1, 0}, {0, 1}, {-1, 0}} {
			next := Cell{3, door.Floor, c.X + d[0], c.Y + d[1]}
			if seen[next] || !w.Objects.data.Walkable(loc, int(next.X), int(next.Y)) {
				continue
			}
			seen[next] = true
			idx := int(next.Y)*floor.Width + int(next.X)
			if idx < len(floor.Tiles) && floor.Tiles[idx] == 0x735 {
				continue
			}
			queue = append(queue, next)
			dx, dy := next.X-door.X, next.Y-door.Y
			if dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 {
				continue
			}
			spots = append(spots, next)
			load[next] = len(w.Objects.cells[next])
		}
	}
	if len(spots) == 0 {
		return false
	}
	var pending []*Cell
	reserve := func(dest *Cell, x, y int32) {
		c := Cell{3, door.Floor, x, y}
		if count, ok := load[c]; !reset && ok && count == 0 {
			*dest = c
			load[c]++
		} else {
			pending = append(pending, dest)
		}
	}
	for i := range moves {
		reserve(&moves[i].to, moves[i].from.X, moves[i].from.Y)
	}
	for i := range layout.items {
		if item := l.House[i]; item != nil {
			reserve(&layout.items[i], item.Fields[75], item.Fields[76])
		}
	}
	for i := range layout.pets {
		if pet := l.HousePets[i]; pet != nil {
			reserve(&layout.pets[i], pet.Fields[71], pet.Fields[72])
		}
	}
	for _, dest := range pending {
		best := spots[0]
		for _, c := range spots[1:] {
			if load[best] == 0 {
				break
			}
			if load[c] < load[best] {
				best = c
			}
		}
		*dest = best
		load[best]++
	}
	return true
}

func (w *World) moveHouseContents(m *houseMigration) bool {
	for _, v := range m.moves {
		if !w.Objects.Move(v.object, v.to) {
			return false
		}
		m.moved++
	}
	return true
}

func (w *World) rollbackHouse(m *houseMigration) {
	for m.moved > 0 {
		m.moved--
		v := m.moves[m.moved]
		w.Objects.Move(v.object, v.from)
	}
}

func (w *World) commitHouse(m *houseMigration, l *character.Login) {
	for i, c := range m.layout.items {
		if c.Floor != 0 {
			l.House[i].Fields[75], l.House[i].Fields[76] = c.X, c.Y
		}
	}
	for i, c := range m.layout.pets {
		if c.Floor != 0 {
			l.HousePets[i].Fields[71], l.HousePets[i].Fields[72] = c.X, c.Y
		}
	}
	for _, v := range m.moves {
		g := w.ground[v.object]
		w.trackGround(v.object, g)
		if pet := g.login.Pets[0]; pet != nil {
			c := v.to
			pet.Fields[3], pet.Fields[4], pet.Fields[5], pet.Fields[6] = 3, c.Floor, c.X, c.Y
		}
	}
}
