package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
	"time"
)

func TestGMDungeons(t *testing.T) {
	s, v, send := gmFixture(t)
	d, p := s.cfg.data, s.links[0]
	d.Dungeons = resource.NewActiveDungeons(2)
	s.dungeonSlots = resource.NewDungeonSlots(2)
	s.dungeonWorkers = resource.DungeonWorkers{Slots: s.dungeonSlots, Queue: resource.NewDungeonQueue(1)}
	s.cfg.messages[614], s.cfg.messages[615] = "outside", "expire"
	exit := point(cell(p))
	in := exit
	in.Group = 1
	check := func(cmd, want string) {
		t.Helper()
		if got := send("[" + cmd + "]"); got != textPacket("Zd", want) {
			t.Fatal(cmd, got, want)
		}
	}
	check("deldungeon2", "outside")
	check("makedungeon 4", "Dungeon config 4 queued.")
	check("makedungeon 5", "GM command failed: dungeon queue full.")
	check("stopdungeon", "Dungeon workers stopped taking new jobs.")
	check("deldungeonflg", "Dungeon clear history reset.")
	if v.login.State.DungeonClears != [3]int32{-1, -1, -1} {
		t.Fatal("history")
	}
	tick := func(sec int64, drain bool) {
		t.Helper()
		if err := s.tickDungeons(t.Context(), game.Tick{Game: time.Unix(sec, 0), Draining: drain}); err != nil {
			t.Fatal(err)
		}
	}
	tick(100, false)
	if s.dungeonWorkers.Queue.Enqueue(5) {
		t.Fatal("claimed after stop")
	}
	enter := func(seq int32) {
		k := resource.DungeonKey{Config: 4, Sequence: seq}
		r := s.dungeonSlots.Reserve(k)
		m := *d.Maps[exit.Location]
		m.ID, m.Sequence, m.DungeonID = r.ID, seq, 4
		c := new(resource.DungeonConfig)
		c.Fields[4] = 125
		if !s.dungeonSlots.Publish(d, r, &m) || !d.Dungeons.Register(k, resource.DungeonRows{}, c, exit, "test", 100, false) || !s.transferPlayers(p, in, time.Unix(100, 0), false, nil) {
			t.Fatal("entry", seq)
		}
	}
	enter(7)
	check("dungeonlimit", "Dungeon time remaining: 2 min 5 sec.")
	if got := send("[dungeonlist]"); got != textPacket("Zd", "(test) :Entrance (0:1:40:30), Floor (1)")+textPacket("Zd", "dungeonlist OK") {
		t.Fatal(got)
	}
	check("deldungeon 1 4 -1", "GM command failed: dungeon missing or cleanup failed.")
	check("deldungeon2", "expire")
	tick(100, false)
	if point(cell(p)) != in {
		t.Fatal("same second")
	}
	check("deldungeon 1 4 7", "Dungeon 4 sequence 7 closed.")
	if point(cell(p)) != exit {
		t.Fatal("evacuation")
	}
	enter(8)
	tick(101, false)
	if point(cell(p)) != in {
		t.Fatal("stale expiry")
	}
	check("deldungeon2", "expire")
	tick(102, true)
	if point(cell(p)) != in {
		t.Fatal("draining")
	}
	v.walk.battle = true
	other := resource.DungeonKey{Config: 10, Sequence: 9}
	if !d.Dungeons.Register(other, resource.DungeonRows{}, &resource.DungeonConfig{}, exit, "other", 100, true) {
		t.Fatal("second dungeon")
	}
	tick(102, false)
	if point(cell(p)) != in || d.Dungeons.Contains(other) {
		t.Fatal("busy instance blocked cleanup")
	}
	v.walk.battle = false
	tick(103, false)
	if point(cell(p)) != exit || d.FindMap(in.Location) != nil {
		t.Fatal("queued expiry")
	}
}
