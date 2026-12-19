package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBoxSchedule(t *testing.T) {
	s := walkServer(t)
	d := s.cfg.data
	s.cfg.setup.Numbers = map[string]int32{"itemboxentrynum": 4}
	d.GeneRates = resource.GeneRates{{50, 10}, {0, 30}}
	d.Dungeons = resource.NewActiveDungeons(2)
	d.Items = &resource.Items{Index: map[int32]int{18003: 0}, Templates: []resource.Template{{Fields: [79]int32{18003}}}}
	s.itemRoll = func(lo, hi int) int { return lo }
	s.boxes.roll = func(lo, hi int32) int32 { return lo }
	add := func(id int32, target int32) *resource.Map {
		k := resource.DungeonKey{Config: id, Sequence: id}
		if !d.Dungeons.Publish(k, resource.DungeonRows{}) {
			t.Fatal("publish")
		}
		cfg := resource.DungeonConfig{}
		cfg.Fields[0], cfg.Fields[51] = id, target
		d.Dungeon.Configs = append(d.Dungeon.Configs, cfg)
		m := &resource.Map{ID: uint32(id), Width: 5, Height: 5, Sequence: id, DungeonID: id, Extension: []byte{1}}
		d.Maps[resource.Location{Group: 1, Floor: uint32(id)}] = m
		return m
	}
	tick := func(sec int64) error {
		return s.tickBoxes(game.Tick{Game: time.Unix(sec, 0), Wall: time.Unix(9876, 0)})
	}
	check := func(sec int64, count, next int32) {
		t.Helper()
		if err := tick(sec); err != nil || s.boxes.current != count || s.boxes.next != next || len(s.world.GroundObjects()) != int(count) {
			t.Fatal(sec, err, s.boxes.current, s.boxes.next)
		}
	}
	add(1, 1)
	check(100, 1, 130)
	h := s.world.GroundObjects()[0]
	if !s.world.ReleaseGround(h) || !s.boxes.remove(h) {
		t.Fatal("remove")
	}
	check(129, 0, 130)
	add(2, 2)
	check(130, 2, 160)
	check(130, 3, 160)
	check(131, 3, 160)
	for _, h := range s.world.GroundObjects() {
		s.world.ReleaseGround(h)
		s.boxes.remove(h)
	}
	check(10000, 1, 10030)
	check(10000, 1, 10030)
	if !d.Dungeons.Release(resource.DungeonKey{Config: 1, Sequence: 1}) {
		t.Fatal("release")
	}
	check(10001, 0, 10030)
	if s.boxes.target != 2 {
		t.Fatal("stale target")
	}
	m := d.Maps[resource.Location{Group: 1, Floor: 2}]
	m.SetWalkable(1, 1, -1)
	check(10030, 0, 10060)
	m.Width = 0
	if err := tick(10060); err == nil || s.boxes.next != 10090 {
		t.Fatal("invalid floor", err, s.boxes.next)
	}
}
