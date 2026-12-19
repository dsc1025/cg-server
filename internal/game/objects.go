package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
)

type Cell struct{ Map, Floor, X, Y int32 }
type Object struct{ Fields [12]int32 }

func (o Object) Cell() Cell { return Cell{o.Fields[2], o.Fields[5], o.Fields[3], o.Fields[4]} }

type Appearance struct {
	NPC    *character.State
	Event  int32
	Pet    *character.Pet
	Item   *character.Item
	Hidden bool
}
type Objects struct {
	appearances  map[Handle[Object]]Appearance
	data         *resource.Data
	slots        Slots[Object]
	cursor, used int
	cells        map[Cell][]Handle[Object]
}

func newObjects(d *resource.Data, capacity int) *Objects {
	return &Objects{data: d, slots: Slots[Object]{limit: capacity}, cells: make(map[Cell][]Handle[Object])}
}
func (o *Objects) contains(c Cell) bool {
	m := o.data.FindMap(resource.Location{Group: int(c.Map), Floor: uint32(c.Floor)})
	return m != nil && c.X >= 0 && c.Y >= 0 && int(c.X) < m.Width && int(c.Y) < m.Height
}
func (o *Objects) Add(v Object) (Handle[Object], bool) {
	if v.Fields[0] == 0 || o.used == o.slots.limit {
		return Handle[Object]{}, false
	}
	for i := 0; i < o.slots.limit; i++ {
		index := o.cursor
		o.cursor = (index + 1) % o.slots.limit
		if index == len(o.slots.entries) {
			o.slots.entries = append(o.slots.entries, slot[Object]{})
		}
		e := &o.slots.entries[index]
		if e.value != nil {
			continue
		}
		c := v.Cell()
		if !o.contains(c) {
			break
		}
		e.generation++
		e.value = &v
		h := Handle[Object]{index, e.generation, &o.slots}
		o.cells[c] = append(o.cells[c], h)
		o.used++
		return h, true
	}
	return Handle[Object]{}, false
}
func (o *Objects) detach(c Cell, h Handle[Object]) bool {
	list := o.cells[c]
	i := slices.Index(list, h)
	if i < 0 {
		return false
	}
	if len(list) == 1 {
		delete(o.cells, c)
	} else {
		o.cells[c] = slices.Delete(list, i, i+1)
	}
	return true
}
func (o *Objects) Remove(h Handle[Object]) bool {
	v, ok := o.slots.Lookup(h)
	if !ok || !o.detach(v.Cell(), h) {
		return false
	}
	delete(o.appearances, h)
	o.slots.entries[h.number].value = nil
	o.used--
	return true
}
func (o *Objects) Move(h Handle[Object], c Cell) bool {
	v, ok := o.slots.Lookup(h)
	if !ok || !o.contains(c) || !o.detach(v.Cell(), h) {
		return false
	}
	v.Fields[2], v.Fields[5], v.Fields[3], v.Fields[4] = c.Map, c.Floor, c.X, c.Y
	o.cells[c] = append(o.cells[c], h)
	return true
}
func (o *Objects) Get(h Handle[Object]) (Object, bool) {
	v, ok := o.slots.Lookup(h)
	if !ok {
		return Object{}, false
	}
	return *v, true
}
func (o *Objects) At(c Cell) []Handle[Object] { return slices.Clone(o.cells[c]) }
func (o *Objects) ByNumber(n int) (Handle[Object], bool) {
	if n < 0 || n >= len(o.slots.entries) || o.slots.entries[n].value == nil {
		return Handle[Object]{}, false
	}
	return Handle[Object]{n, o.slots.entries[n].generation, &o.slots}, true
}
func (o *Objects) RaiseFieldPetLoyalty() int {
	changed := 0
	for h, a := range o.appearances {
		if a.Pet == nil || a.Pet.Fields[0] != 3 || a.Pet.Fields[51] >= 5000 {
			continue
		}
		if obj, ok := o.Get(h); ok && obj.Fields[0] == 1 {
			a.Pet.Fields[51] = 5000
			changed++
		}
	}
	return changed
}

func (o *Objects) SetGold(h Handle[Object], amount int32) bool {
	v, ok := o.slots.Lookup(h)
	if !ok || v.Fields[0] != 3 {
		return false
	}
	v.Fields[1] = amount
	return true
}
func (o *Objects) SetTime(h Handle[Object], now int32) bool {
	v, ok := o.slots.Lookup(h)
	if !ok {
		return false
	}
	v.Fields[10], v.Fields[11] = now, now>>31
	return true
}

func (o *Objects) SetAppearance(h Handle[Object], a Appearance) bool {
	v, ok := o.Get(h)
	if !ok {
		return false
	}
	switch v.Fields[0] {
	case 1:
		if (a.NPC == nil) == (a.Pet == nil) || a.Item != nil {
			return false
		}
	case 2:
		if a.Item == nil || a.NPC != nil || a.Pet != nil {
			return false
		}
	default:
		return false
	}
	if o.appearances == nil {
		o.appearances = make(map[Handle[Object]]Appearance)
	}
	o.appearances[h] = a
	return true
}
func (o *Objects) Appearance(h Handle[Object]) Appearance { return o.appearances[h] }
