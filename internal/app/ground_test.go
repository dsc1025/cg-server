package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"strings"
	"testing"
	"time"
)

func TestGroundWatchVisibility(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	c := cell(p)
	item := &character.Item{Fields: [79]int32{3: 27}, Text: [13]string{6: "IDTW"}}
	h, ok := s.world.PlaceBox(c, item, 100)
	if !ok {
		t.Fatal("place")
	}
	s.boxes = boxRuntime{current: 1, entries: []boxGroup{{current: 1, items: map[game.Handle[game.Object]]bool{h: true}}}}
	if err := s.tickWalk(game.Tick{Game: time.Unix(200, 0)}); err != nil {
		t.Fatal(err)
	}
	for _, i := range []int{2, 4, 9} {
		q := s.links[i]
		s.watchGround(q, s.observer(q), 1)
	}
	v.login.State.OtherFlags |= 64
	s.watchGround(p, v, 1)
	v.login.State.OtherFlags &^= 64
	if !s.world.GroundActive(h) || s.boxes.current != 1 {
		t.Fatal("idle, distant or hidden watcher")
	}
	for _, i := range []int{1, 0, 3} {
		q := s.links[i]
		s.watchGround(q, s.observer(q), 1)
	}
	if s.world.GroundActive(h) || s.boxes.current != 0 || len(s.boxes.entries[0].items) != 0 {
		t.Fatal("box release")
	}
	for i := 0; i < 10; i++ {
		want := "end\n"
		if i <= 5 || i == 7 {
			want = Numbers("uSB", int32(h.Number())) + want
		}
		s.sendSelection(s.links[i], []byte("end\n"))
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatalf("slot %d got %q want %q: %v", i, buf, want, err)
		}
	}
}

func TestWatchPickupAndFailure(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	c := cell(p)
	s.watchTime = 200
	item := &character.Item{Text: [13]string{6: "IDTW"}}
	h, ok := s.world.PlaceBox(c, item, 100)
	if !ok || s.pickup(p, v, -1, time.Unix(200, 0)) == "" || v.login.Items[9] != item {
		t.Fatal("pickup")
	}
	s.watchGround(p, v, 1)
	if s.world.GroundActive(h) || v.login.Items[9] != item || len(v.presence.Items) != 2 {
		t.Fatal("stale ground ownership")
	}
	bad, ok := s.world.PlaceBox(c, &character.Item{Text: [13]string{0: strings.Repeat("x", 32), 6: "IDBW"}}, 100)
	if !ok {
		t.Fatal("place")
	}
	s.watchGround(p, v, 1)
	if s.world.GroundActive(bad) || s.checkWatches(game.Tick{}) == nil {
		t.Fatal("notification failure must not retain object")
	}
}

func TestWatchDungeonKey(t *testing.T) {
	s := walkServer(t)
	c := game.Cell{Map: 1, Floor: 101, X: 4, Y: 4}
	s.cfg.data.Dungeons = resource.NewActiveDungeons(2)
	if !s.cfg.data.Dungeons.Register(resource.DungeonKey{Config: 8, Sequence: 7}, resource.DungeonRows{}, new(resource.DungeonConfig), point(cell(s.links[0])), "test", 100, false) {
		t.Fatal("register")
	}
	s.cfg.data.Maps[point(c).Location] = &resource.Map{ID: 101, Width: 10, Height: 10, Sequence: 7, DungeonID: 8}
	s.boxes = boxRuntime{current: 2, entries: []boxGroup{
		{key: resource.DungeonKey{Sequence: 6, Config: 8}, target: 1, current: 1},
		{key: resource.DungeonKey{Sequence: 7, Config: 8}, target: 1, current: 1},
	}}
	h, ok := s.world.PlaceBox(c, &character.Item{Fields: [79]int32{3: 27}, Text: [13]string{6: "IDTW"}}, 100)
	if !ok {
		t.Fatal("place")
	}
	s.watchTime = 1299
	s.watchArea(c, nil, nil, 0)
	if !s.world.GroundActive(h) {
		t.Fatal("early")
	}
	s.watchTime++
	s.watchArea(c, nil, nil, 0)
	s.watchArea(c, nil, nil, 0)
	if s.world.GroundActive(h) || s.boxes.current != 1 || s.boxes.entries[0].current != 1 || s.boxes.entries[1].current != 0 {
		t.Fatal(s.boxes)
	}
}

func TestWatchPetWalkThenExpiry(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	pet := &character.Pet{Fields: [73]int32{0: 3}}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool { l.Pets = map[int]*character.Pet{0: pet}; return true }) {
		t.Fatal("pet")
	}
	h, ok := s.world.DropAsset(v.presence, &v.login, cell(p), 0, true, 100, 0, func() bool { return true })
	if !ok {
		t.Fatal("drop")
	}
	s.cfg.setup.Numbers = map[string]int32{"petdeletetime": 10}
	rolls := 0
	s.itemRoll = func(lo, hi int) int {
		rolls++
		if hi == 30 {
			return 1
		}
		return 2
	}
	s.watchTime = 110
	s.watchGround(p, v, 1)
	if rolls != 2 || pet.Fields[5] != 41 || s.petWatchErr != nil {
		t.Fatal(rolls, pet.Fields, s.petWatchErr)
	}
	pet.Fields[5]++
	s.watchGround(p, v, 1)
	if rolls != 4 || s.petWatchErr == nil || s.checkWatches(game.Tick{}) != s.petWatchErr || !s.world.GroundActive(h) {
		t.Fatal("pet walk failure was not propagated")
	}
	pet.Fields[5]--
	s.watchTime++
	s.watchGround(p, v, 1)
	if rolls != 4 || s.world.GroundActive(h) {
		t.Fatal("expired pet reacted")
	}
}

func TestGroundExpiryBoundaries(t *testing.T) {
	s := walkServer(t)
	c := cell(s.links[0])
	s.cfg.setup.Numbers = map[string]int32{"golddeletetime": 10}
	s.cfg.runtime.Rules.ItemDeleteTime = 10 * time.Second
	gold, ok := s.world.DropGold(c, 1, 100)
	if !ok {
		t.Fatal("drop gold")
	}
	item := &character.Item{Text: [13]string{6: "IDTW"}}
	h, ok := s.world.PlaceBox(c, item, 100)
	if !ok {
		t.Fatal("place item")
	}
	watch := func(now int32) {
		s.watchTime = now
		s.watchGround(s.links[0], s.observer(s.links[0]), 1)
	}
	watch(110)
	if !s.world.GroundActive(gold) || s.world.GroundActive(h) {
		t.Fatal("gold expires strictly after the limit, item at the limit")
	}
	watch(111)
	if s.world.GroundActive(gold) {
		t.Fatal("gold retained")
	}
	gold, ok = s.world.DropGold(c, 1, 1<<31-1)
	if !ok {
		t.Fatal("drop gold at signed boundary")
	}
	h, ok = s.world.PlaceBox(c, item, 100)
	if !ok {
		t.Fatal("replace item")
	}
	s.cfg.runtime.Rules.ItemDeleteTime = (1 << 31) * time.Second
	watch(101)
	if !s.world.GroundActive(h) {
		t.Fatal("unsigned item lifetime truncated")
	}
	watch(-1<<31 + 200)
	if !s.world.GroundActive(gold) || s.world.GroundActive(h) {
		t.Fatal("timestamp width")
	}
}
