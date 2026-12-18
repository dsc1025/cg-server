package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func worldData() *resource.Data {
	d := new(resource.Data)
	d.Maps = resource.Maps{{Floor: 1}: &resource.Map{Width: 3, Height: 2}}
	return d
}
func TestObjectCursor(t *testing.T) {
	o := newObjects(worldData(), 3)
	obj := Object{[12]int32{3, 10, 0, 0, 0, 1}}
	a, _ := o.Add(obj)
	b, _ := o.Add(obj)
	if !o.Remove(a) {
		t.Fatal()
	}
	c, _ := o.Add(obj)
	d, _ := o.Add(obj)
	if c.Number() != 2 || d.Number() != 0 || o.Remove(a) || o.Move(a, obj.Cell()) || o.SetTime(a, 1) {
		t.Fatal("stale")
	}
	if _, ok := o.Add(obj); ok || !o.Move(b, obj.Cell()) || o.Move(c, Cell{X: 3, Floor: 1}) {
		t.Fatal("bounds")
	}
	list := o.At(obj.Cell())
	if len(list) != 3 || list[0] != c || list[1] != d || list[2] != b {
		t.Fatal("cell order")
	}
	if !o.SetGold(c, 33) || !o.SetTime(c, -4) {
		t.Fatal()
	}
	v, _ := o.Get(c)
	if v.Fields[1] != 33 || v.Fields[10] != -4 || v.Fields[11] != -1 {
		t.Fatal(v)
	}
	if !o.Move(c, Cell{X: 1, Floor: 1}) || !o.Remove(c) || !o.Remove(d) || !o.Remove(b) || len(o.cells) != 0 || o.used != 0 {
		t.Fatal("leak")
	}
}
func TestWorldRollback(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 1, Pets: 2, Items: 4, Objects: 1, Battles: 1, NPCs: 2})
	if err != nil {
		t.Fatal(err)
	}
	k := character.Key{Account: "a", Registration: 5}
	id := session.ID{Serial: 1}
	l := &character.Login{State: character.State{CDKey: "a", Registration: 5, Floor: 1, MaxPoolItemHaveLimit: 20, MaxPoolPetHaveLimit: 5}, Items: []*character.Item{{}}, Pets: map[int]*character.Pet{2: {Equipment: [5]*character.Item{1: {}}}}, Bank: map[int]*character.Item{1: {}, 2: {}}, BankPets: map[int]*character.Pet{3: {}}}
	if _, ok := w.Enter(id, k, l); ok || w.Objects.used != 0 || len(w.byKey) != 0 || len(w.items.free) != 3 {
		t.Fatal("partial admission")
	}
	delete(l.Bank, 2)
	p, ok := w.Enter(id, k, l)
	if !ok || len(p.Pets) != 2 || len(p.Items) != 3 || p.Items[0].Number() != 1 {
		t.Fatal("admission")
	}
	pet, ok := w.Pet(p.Pets[0])
	item, found := w.Item(p.Items[1])
	if !ok || !found || item.Owner != p.Actor || item.Pet != p.Pets[0] || pet.Owner != p.Actor || pet.Slot != 2 {
		t.Fatal("owner")
	}
	if _, ok := w.Enter(id, k, l); ok || !w.Leave(p) {
		t.Fatal("duplicate")
	}
	next, ok := w.Enter(id, k, l)
	if !ok || w.Leave(p) || w.Objects.Remove(p.Object) {
		t.Fatal("stale owner")
	}
	if _, ok := w.Item(p.Items[0]); ok || !w.Leave(next) {
		t.Fatal("stale item")
	}
}
func TestSlotOrder(t *testing.T) {
	s, _ := NewSlots[int](1, 3)
	a, _ := s.Acquire(1)
	b, _ := s.Acquire(2)
	s.Release(a)
	s.Release(b)
	for _, n := range []int{3, 1, 2} {
		h, ok := s.Acquire(1)
		if !ok || h.Number() != n {
			t.Fatal(n, h)
		}
	}
}
