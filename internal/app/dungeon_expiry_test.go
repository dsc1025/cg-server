package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestDungeonExpiryRetryAndReuse(t *testing.T) {
	s := walkServer(t)
	d, p := s.cfg.data, s.links[0]
	d.Dungeons = resource.NewActiveDungeons(2)
	s.dungeonSlots = resource.NewDungeonSlots(2)
	k := resource.DungeonKey{Config: 4, Sequence: 7}
	r := s.dungeonSlots.Reserve(k)
	exit := point(cell(p))
	in := exit
	in.Group = 1
	m := *d.Maps[exit.Location]
	m.ID, m.Sequence, m.DungeonID = r.ID, k.Sequence, k.Config
	c := new(resource.DungeonConfig)
	c.Fields[4] = 10
	if !s.dungeonSlots.Publish(d, r, &m) || !d.Dungeons.Register(k, resource.DungeonRows{}, c, exit, "test", 100, false) || !s.transferPlayers(p, in, time.Unix(100, 0), false, nil) {
		t.Fatal("entry", exit, in)
	}
	d.Warps = map[resource.Point]resource.Point{exit: in, in: exit}
	d.NPCs = []resource.NPC{{Type: 0, Fields: [22]int32{0: 1, 2: 7}, Argument: "1|1"}, {Type: 0, Fields: [22]int32{0: 1, 2: 7, 5: 1, 6: 1}}, {Type: 0}}
	d.Encounters = []resource.Encounter{{4, 7, 1}, {4, 8, 1}}
	d.Areas = []resource.Area{{Fields: [33]int32{3: 7, 4: 1}}}
	gold, ok := s.world.DropGold(cell(p), 10, 100)
	if !ok || !s.expireDungeons(time.Unix(110, 0)) || point(cell(p)) != in {
		t.Fatal("premature evacuation")
	}
	v := s.observer(p)
	v.walk.busy = true
	if s.expireDungeons(time.Unix(111, 0)) || d.FindMap(in.Location) == nil || s.dungeonSlots.Reserve(k) != nil {
		t.Fatal("busy player lost map")
	}
	if _, ok := s.world.Objects.Get(gold); ok {
		t.Fatal("gold left behind")
	}
	v.walk.busy = false
	left, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{3, 1, 1, 40, 30, 1}})
	if !ok || s.expireDungeons(time.Unix(112, 0)) || point(cell(p)) != exit || d.Maps[in.Location] == nil || !s.world.Objects.Remove(left) {
		t.Fatal("released occupied floor")
	}
	if !s.expireDungeons(time.Unix(112, 0)) || point(cell(p)) != exit || d.Maps[in.Location] != nil || len(d.Warps) != 0 || d.Dungeons.Contains(k) {
		t.Fatal("retry")
	}
	if d.NPCs[0].Type != -1 || d.NPCs[1].Type != -1 || d.NPCs[2].Type != 0 || d.Areas[0].Fields[4] != -1 || d.Encounters[0][2] != -1 || d.Encounters[1][2] != 1 {
		t.Fatal("definitions")
	}
	k.Sequence++
	next := s.dungeonSlots.Reserve(k)
	if next == nil || next.ID != r.ID || s.dungeonSlots.Cancel(r) || s.dungeonSlots.Publish(d, next, &m) || !s.dungeonSlots.Cancel(next) {
		t.Fatal("reuse")
	}
}
