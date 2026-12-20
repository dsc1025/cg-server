package app

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/storage"
)

func checkHouseRecovery(t *testing.T, cfg settings) {
	s, _ := visibilityServer(t)
	d := cfg.data
	w, err := game.NewWorld(d, game.Capacity{Connections: 2, Items: 10, Pets: 4, Objects: 10, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	t.Run("MoveClearOfDoor", func(t *testing.T) {
		w, err := game.NewWorld(d, game.Capacity{Connections: 1, Items: 20, Pets: 5, Objects: 26, Battles: 1})
		if err != nil {
			t.Fatal(err)
		}
		link := s.links[0]
		l := &character.Login{State: s.observer(link).login.State}
		l.State.Floor, l.State.X, l.State.Y = 1000, 187, 17
		l.State.HouseID = 1
		p, ok := w.Enter(link.entry.ID, link.owner, l)
		if !ok {
			t.Fatal("enter")
		}
		defer w.Leave(p)
		for _, id := range []int32{2, 3, 1, 1800} {
			door, ok := w.HouseInstance(id, p.Actor.Number())
			if !ok {
				t.Fatal("room", id)
			}
			l.House = make(map[int]*character.Item)
			l.HousePets = make(map[int]*character.Pet)
			for _, room := range d.Rooms {
				if room[0] != id {
					continue
				}
				for i := range int(room[9]) {
					l.House[i] = &character.Item{Fields: [79]int32{75: door.X, 76: door.Y}}
				}
				for i := range int(room[10]) {
					l.HousePets[i] = &character.Pet{Fields: [73]int32{71: door.X, 72: door.Y}}
				}
			}
			if !w.SetGMRoom(p, l, id, 500, nil) {
				t.Fatal("move", id)
			}
			spots := make(map[[2]int32]bool)
			check := func(x, y int32) {
				dx, dy := x-door.X, y-door.Y
				if dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 || !d.Walkable(point(door).Location, int(x), int(y)) {
					t.Fatal("unsafe spot", id, x, y)
				}
				spots[[2]int32{x, y}] = true
			}
			for _, item := range l.House {
				check(item.Fields[75], item.Fields[76])
			}
			for _, pet := range l.HousePets {
				check(pet.Fields[71], pet.Fields[72])
			}
			t.Logf("room %d, %d assets, %d distinct spots", id, len(l.House)+len(l.HousePets), len(spots))
			if len(spots) != len(l.House)+len(l.HousePets) {
				t.Fatal("unexpected stacking", id)
			}
		}
	})
	var cells [2]game.Cell
	for i := range cells {
		c, ok := w.HouseInstance(1, i)
		if !ok {
			t.Fatal("room 1", i)
		}
		cells[i] = c
	}
	a, b := d.FindMap(point(cells[0]).Location), d.FindMap(point(cells[1]).Location)
	if a == b || a.Width != b.Width || a.Height != b.Height || &a.Tiles[0] == &b.Tiles[0] || &a.Objects[0] == &b.Objects[0] {
		t.Fatal("shared map storage")
	}
	found := false
	for i := range a.Tiles {
		x, y := i%a.Width, i/a.Width
		if d.Walkable(point(cells[0]).Location, x, y) && d.Walkable(point(cells[1]).Location, x, y) {
			for j := range cells {
				cells[j].X, cells[j].Y = int32(x), int32(y)
			}
			found = true
			break
		}
	}
	if !found {
		t.Fatal("no common walkable cell")
	}
	var selected [2]storage.Selected
	for i := range selected {
		v := s.observer(s.links[i])
		l := &v.login
		l.State.HouseID = 1
		l.Items = make([]*character.Item, 28)
		l.Pets = map[int]*character.Pet{}
		c := cells[i]
		l.House = map[int]*character.Item{4: {Fields: [79]int32{0: int32(501 + i), 75: c.X, 76: c.Y}}}
		l.HousePets = map[int]*character.Pet{3: {Fields: [73]int32{0: 3, 71: c.X, 72: c.Y}, UUID: l.State.CDKey, Equipment: [5]*character.Item{2: {Fields: [79]int32{0: int32(701 + i)}}}}}
		reloadExchange(t, v)
		snap, err := v.bundle.LoginSnapshot(v.lock.Key, l, l.State, [5]int32{})
		if err != nil {
			t.Fatal(err)
		}
		selected[i] = storage.Selected{Lock: v.lock, Bundle: snap.Copy(), Limits: storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}}
	}
	for round := range 2 {
		var residents [2]*game.Presence
		var logins [2]*character.Login
		for index := range 2 {
			i := index ^ round
			sel := selected[i]
			l, err := sel.DecodeLogin()
			if err != nil {
				t.Fatal(err)
			}
			l.State.MapID, l.State.Floor, l.State.X, l.State.Y = 3, cells[index].Floor, 0, 0
			p, ok := w.Enter(s.links[i].entry.ID, sel.Lock.Key, l)
			if !ok || p.Actor.Number() != index || !w.RestoreHouse(p, l, 50, cfg.primary, nil) {
				t.Fatal("enter", round, i)
			}
			residents[index], logins[index] = p, l
		}
		for index, c := range cells {
			i := index ^ round
			l, p := logins[index], residents[index]
			captured, save, ok := w.HouseSnapshot(p, l, 51, true)
			if !ok || !w.HouseSaving(c) || w.HouseSaving(cells[1-index]) {
				t.Fatal("floor freeze", i)
			}
			if len(captured.House) != 1 || len(captured.HousePets) != 1 || captured.House[0].Fields[0] != int32(501+i) || captured.HousePets[0].UUID != l.State.CDKey || captured.HousePets[0].Equipment[2].Fields[0] != int32(701+i) {
				t.Fatal("ownership", round, i)
			}
			sel := &selected[i]
			snap, err := sel.Bundle.LoginSnapshot(sel.Lock.Key, captured, l.State, [5]int32{})
			if err != nil {
				t.Fatal(err)
			}
			if round == 0 {
				original, err := sel.DecodeLogin()
				if err != nil || original.House[4].Fields[0] != int32(501+i) || original.HousePets[3].UUID != l.State.CDKey {
					t.Fatal("source modified", i)
				}
			}
			sel.Bundle = snap.Copy()
			save.Finish(true, nil)
			save.Finish(true, nil)
			if len(w.GroundObjects()) != 2*(1-index) {
				t.Fatal("cross release", round, index)
			}
		}
		for i := range residents {
			if !w.Leave(residents[i]) {
				t.Fatal("leave")
			}
		}
	}
}
