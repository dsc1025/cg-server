package app

import (
	"context"
	"errors"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
)

type houseRetryStore struct {
	entryStore
	attempts int
}

func (db *houseRetryStore) Save(ctx context.Context, k storage.Lock, s storage.Snapshot, l storage.Limits) error {
	db.attempts++
	if db.attempts == 1 {
		return errors.New("retry house save")
	}
	return db.entryStore.Save(ctx, k, s, l)
}

func TestHouseSaveRetry(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	d := s.cfg.data
	d.Rooms = [][18]int32{{0: 1, 7: 1, 8: 1, 15: 20, 16: 35}}
	m := &resource.Map{Width: 10, Height: 10, HouseRoom: 1}
	m.SetWalkable(1, 2, 1)
	m.SetWalkable(2, 2, 1)
	m.SetWalkable(2, 3, 1)
	d.Maps[resource.Location{Group: 3, Floor: 21}] = m
	a := &v.login.State
	a.HouseID = 1
	v.login.Pets = map[int]*character.Pet{}
	v.login.House = map[int]*character.Item{0: {Fields: [79]int32{0: 200, 75: 2, 76: 3}}, 1: {Fields: [79]int32{0: 201, 75: 20, 76: 3}}}
	v.login.HousePets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3, 71: 2, 72: 3}, UUID: "room", Equipment: [5]*character.Item{4: {Fields: [79]int32{0: 900}}}}, 1: {Fields: [73]int32{0: 3, 71: 20, 72: 3}}}
	restore := func() bool { return s.world.RestoreHouse(v.presence, &v.login, 50, s.cfg.primary, nil) }
	if restore() || len(s.world.GroundObjects()) != 0 || len(v.login.House) != 2 || len(v.login.HousePets) != 2 {
		t.Fatal("partial restore")
	}
	delete(v.login.House, 1)
	delete(v.login.HousePets, 1)
	if !restore() || !restore() || len(v.login.House) != 0 || len(v.login.HousePets) != 0 {
		t.Fatal("restore")
	}
	objects := s.world.GroundObjects()
	if len(objects) != 2 {
		t.Fatal(objects)
	}
	c := game.Cell{Map: 3, Floor: 21, X: 2, Y: 3}
	reloadExchange(t, v)
	v.position = positionRules{data: d, roll: s.itemRoll}
	v.limits = storage.Limits{Skills: 15, Bag: 28, BankItems: 20, BankPets: 5}
	db := &houseRetryStore{}
	db.locked = v.lock
	q := testOrdered(t, 3)
	s.saves.queue, s.saves.db, s.saves.table = q, db, s.table
	removed := map[game.Handle[game.Object]]int{}
	s.saves.houseNotice = func(h game.Handle[game.Object], remove bool) {
		if !remove || !s.world.GroundActive(h) {
			t.Fatal("stale notification")
		}
		removed[h]++
	}
	other := s.observer(s.links[1])
	other.login.State.MapID, other.login.State.Floor = 3, 21
	other.login.State.ItemLimit = 28
	other.login.Items = make([]*character.Item, 28)
	checkFrozen := func() {
		t.Helper()
		for _, h := range objects {
			o, ok := s.world.Objects.Get(h)
			if !ok || !s.world.FrozenGround(h) || s.world.ReleaseGround(h) {
				t.Fatal("asset not frozen", h)
			}
			slot := 8
			if o.Fields[0] == 1 {
				slot = 0
			}
			if _, ok := s.world.PickAsset(other.presence, &other.login, h, slot, func() bool {
				t.Fatal("pickup while saving", h)
				return true
			}); ok {
				t.Fatal("pickup", h)
			}
		}
	}
	if !s.logout(p.entry.ID, p.owner) {
		t.Fatal("logout")
	}
	checkFrozen()
	drainUntil(t, q, func() bool { return len(q.pending) == 1 && q.pending[0].phase == retryable })
	if !s.world.HouseSaving(c) || db.saves != 0 {
		t.Fatal("failed save lost freeze")
	}
	s.watchTime = 100000
	s.watchArea(c, nil, nil, 0)
	checkFrozen()
	if err := s.saves.results(game.Tick{}); err != nil {
		t.Fatal(err)
	}
	checkFrozen()
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	if s.world.HouseSaving(c) || len(s.world.GroundObjects()) != 0 {
		t.Fatal("automatic retry did not release room")
	}
	v.houseSave.Finish(true, s.saves.houseNotice)
	for _, h := range objects {
		if removed[h] != 1 {
			t.Fatal("release count", h, removed[h])
		}
	}
	if s.world.HouseSaving(c) || db.saves != 1 || db.attempts != 2 || len(s.world.GroundObjects()) != 0 {
		t.Fatal("commit")
	}
	selected := storage.Selected{Lock: v.lock, Bundle: db.data, Limits: v.limits}
	loaded, err := selected.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	if len(loaded.House) != 1 || len(loaded.HousePets) != 1 || loaded.House[0].Fields[0] != 200 || loaded.House[0].Fields[75] != 2 || loaded.HousePets[0].Fields[72] != 3 || loaded.HousePets[0].UUID != "room" || loaded.HousePets[0].Equipment[4].Fields[0] != 900 {
		t.Fatal("storage2")
	}
	clear(loaded.House)
	clear(loaded.HousePets)
	snap, err := db.data.LoginSnapshot(v.lock.Key, loaded, loaded.State, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	selected.Bundle = snap.Copy()
	loaded, err = selected.DecodeLogin()
	if err != nil || len(loaded.House) != 0 || len(loaded.HousePets) != 0 {
		t.Fatal("stale rows", err)
	}
}

func TestHouseMoveWallRecovery(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	d := s.cfg.data
	d.Rooms = [][18]int32{
		{0: 1, 7: 5, 8: 6, 15: 20, 16: 21},
		{0: 2, 7: 4, 8: 8, 15: 30, 16: 31},
	}
	for _, room := range d.Rooms {
		m := &resource.Map{Width: 10, Height: 10, HouseRoom: room[0], Extension: []byte{1}}
		if room[0] == 1 {
			m.SetWalkable(3, 7, -1)
		}
		d.Maps[resource.Location{Group: 3, Floor: uint32(room[16])}] = m
	}
	l := &v.login
	l.State.HouseID = 2
	l.House = map[int]*character.Item{0: {Fields: [79]int32{0: 200, 75: 3, 76: 7}}}
	l.HousePets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3, 71: 3, 72: 7}, UUID: "room"}}
	restore := func() bool { return s.world.RestoreHouse(v.presence, l, 50, s.cfg.primary, nil) }
	if !restore() {
		t.Fatal("source restore")
	}
	l.House[1] = &character.Item{Fields: [79]int32{0: 201, 75: 4, 76: 4}}
	if !s.world.SetGMRoom(v.presence, l, 1, 100, s.cfg.messages) {
		t.Fatal("move")
	}
	door := game.Cell{Map: 3, Floor: 21, X: 5, Y: 6}
	if len(s.world.Objects.At(door)) != 0 || !restore() || len(s.world.Objects.At(game.Cell{Map: 3, Floor: 21, X: 4, Y: 4})) != 1 {
		t.Fatal("move must relocate blocked assets and preserve walkable positions")
	}
	snapshot, save, ok := s.world.HouseSnapshot(v.presence, l, 50, true)
	if !ok || len(snapshot.House) != 2 || len(snapshot.HousePets) != 1 {
		t.Fatal("snapshot")
	}
	save.Finish(true, nil)
	l.House, l.HousePets = snapshot.House, snapshot.HousePets
	for _, item := range l.House {
		item.Fields[75], item.Fields[76] = 3, 7
	}
	l.HousePets[0].Fields[71], l.HousePets[0].Fields[72] = 3, 7
	if !restore() || !restore() || len(s.world.Objects.At(door)) != 0 || len(s.world.GroundObjects()) != 3 {
		t.Fatal("recover old wall coordinates exactly once")
	}
}

func TestHouseEmptyAndExpired(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	d := s.cfg.data
	d.Rooms = [][18]int32{{0: 1, 7: 1, 8: 1, 15: 20, 16: 35}, {0: 7, 1: 1, 15: 40, 16: 40}}
	m := &resource.Map{Width: 10, Height: 10, HouseRoom: 1}
	m.SetWalkable(1, 1, 1)
	m.SetWalkable(2, 1, 1)
	m.SetWalkable(3, 1, 1)
	d.Maps[resource.Location{Group: 3, Floor: 21}] = m
	v.login.State.HouseID = 1
	c := game.Cell{Map: 3, Floor: 21, X: 1, Y: 1}
	_, save, ok := s.world.HouseSnapshot(v.presence, &v.login, 50, true)
	if !ok || !s.world.HouseSaving(c) {
		t.Fatal("empty floor")
	}
	if _, ok := s.world.PlaceBox(c, new(character.Item), 50); ok {
		t.Fatal("frozen")
	}
	save.Finish(false, nil)
	v.login.State.HouseID, v.login.State.HouseLimit = 7, 50
	v.login.House = map[int]*character.Item{0: {Fields: [79]int32{75: 20, 76: 2}}}
	v.login.HousePets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3, 71: 20, 72: 2}}}
	if !s.world.RestoreHouse(v.presence, &v.login, 50, s.cfg.primary, nil) || v.login.State.HouseID != 1 || v.login.State.HouseLimit != 0 || len(s.world.Objects.At(c)) != 0 || len(s.world.Objects.At(game.Cell{Map: 3, Floor: 21, X: 3, Y: 1})) != 2 {
		t.Fatal("expired recovery")
	}
}
