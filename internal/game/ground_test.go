package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/session"
	"testing"
)

func TestGroundOwnership(t *testing.T) {
	w, err := NewWorld(worldData(), Capacity{Connections: 2, Items: 3, Pets: 1, Objects: 3, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	var players [2]*Presence
	var logins [2]*character.Login
	item := &character.Item{}
	pet := &character.Pet{Equipment: [5]*character.Item{{}}}
	for i, key := range []string{"a", "b"} {
		l := &character.Login{State: character.State{CDKey: key, Registration: 1, WhichType: 1, Floor: 1, X: int32(i), ItemLimit: 28}, Items: make([]*character.Item, 28)}
		if i == 0 {
			l.Items[8] = item
			l.Pets = map[int]*character.Pet{0: pet}
		}
		p, ok := w.Enter(session.ID{Slot: i, Serial: 1}, character.Key{Account: character.AccountID(key), Registration: 1}, l)
		if !ok {
			t.Fatal("enter")
		}
		players[i], logins[i] = p, l
	}
	a, b := players[0], players[1]
	l, other := logins[0], logins[1]
	id, petID := a.Items[0], a.Pets[0]
	accept := func() bool { return true }
	c := Cell{Floor: 1, X: 1, Y: 1}
	h, ok := w.DropAsset(a, l, c, 8, false, 10, 0, accept)
	if !ok || l.Items[8] != nil || len(w.Objects.At(c)) != 1 {
		t.Fatal("drop")
	}
	if _, ok := w.PickAsset(b, other, h, 8, func() bool {
		item.Fields[9] = 10
		return false
	}); ok || other.Items[8] != nil || item.Fields[9] != 0 {
		t.Fatal("pickup rollback")
	}
	if _, ok := w.PickAsset(b, other, h, 8, accept); !ok || other.Items[8] != item {
		t.Fatal("pickup")
	}
	if _, ok := w.PickAsset(a, l, h, 8, accept); ok || len(w.Objects.At(c)) != 0 || b.Items[0] != id {
		t.Fatal("duplicate pickup")
	}
	h, ok = w.DropAsset(a, l, c, 0, true, 11, 80, accept)
	if !ok || !w.Leave(a) || !w.ReleaseGround(h) || w.ReleaseGround(h) {
		t.Fatal("pet release")
	}
	if _, ok := w.Pet(petID); ok || len(w.items.free) != 1 || len(w.GroundObjects()) != 0 {
		t.Fatal("pet gear leak")
	}
	h, ok = w.DropAsset(b, other, c, 8, false, 12, 0, accept)
	party := map[*Presence]*character.Login{b: other}
	if !ok || w.OpenBox(h, item, party, func() bool {
		other.State.Gold = 1
		return false
	}) || other.State.Gold != 0 || len(w.GroundObjects()) != 1 {
		t.Fatal("box rollback")
	}
	if !w.OpenBox(h, item, party, accept) || w.OpenBox(h, item, party, accept) || len(w.GroundObjects()) != 0 {
		t.Fatal("duplicate box")
	}
	h, ok = w.PlaceBox(c, item, 13)
	if !ok || !w.GroundActive(h) {
		t.Fatal("box placement")
	}
	for _, floor := range w.Objects.data.Maps {
		floor.Sequence++
	}
	if w.GroundActive(h) || w.OpenBox(h, item, party, accept) || !w.ReleaseGround(h) || w.ReleaseGround(h) {
		t.Fatal("reused floor")
	}
}
