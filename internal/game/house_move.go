package game

import "github.com/dsc1025/cg-server/internal/character"

type houseMove struct {
	object Handle[Object]
	from   Cell
}
type houseMigration struct {
	target Cell
	reset  bool
	moves  []houseMove
	moved  int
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
	m.target, m.reset = to, w.houseRoom(target)[1] != 0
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
			m.moves = append(m.moves, houseMove{h, o.Cell()})
		}
	}
	return items <= 20 && pets <= 5
}

func (w *World) houseTarget(m *houseMigration, x, y int32) Cell {
	c := m.target
	c.X, c.Y = x, y
	if m.reset || !w.Objects.contains(c) {
		return m.target
	}
	return c
}

func (w *World) moveHouseContents(m *houseMigration) bool {
	for _, v := range m.moves {
		if !w.Objects.Move(v.object, w.houseTarget(m, v.from.X, v.from.Y)) {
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
	if m.target.Floor == 0 {
		return
	}
	for _, item := range l.House {
		c := w.houseTarget(m, item.Fields[75], item.Fields[76])
		item.Fields[75], item.Fields[76] = c.X, c.Y
	}
	for _, pet := range l.HousePets {
		c := w.houseTarget(m, pet.Fields[71], pet.Fields[72])
		pet.Fields[71], pet.Fields[72] = c.X, c.Y
	}
	for _, v := range m.moves {
		g := w.ground[v.object]
		w.trackGround(v.object, g)
		if pet := g.login.Pets[0]; pet != nil {
			c := w.houseTarget(m, v.from.X, v.from.Y)
			pet.Fields[3], pet.Fields[4], pet.Fields[5], pet.Fields[6] = 3, c.Floor, c.X, c.Y
		}
	}
}
