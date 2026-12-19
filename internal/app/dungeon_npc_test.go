package app

import (
	"maps"
	"slices"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/random"
	"github.com/dsc1025/cg-server/internal/resource"
)

func checkDungeonNPCs(t *testing.T, cfg settings) {
	d := *cfg.data
	d.Maps = maps.Clone(d.Maps)
	d.Warps = maps.Clone(d.Warps)
	d.Encounters = slices.Clone(d.Encounters)
	d.NPCs = slices.Clone(d.NPCs)
	template := -1
	for i, n := range d.NPCs {
		if n.TypeName() != "BossBox" {
			continue
		}
		if template != -1 || n.Fields[1] != 770011 || n.Fields[20] != 0 {
			t.Fatal("unexpected BossBox template", n)
		}
		template = i
	}
	if template < 0 {
		t.Fatal("missing 770011")
	}
	if len(d.Dungeons.Keys()) != 0 || len(d.NPCs) != d.BaseNPCCount {
		t.Fatal("old dungeon loaded")
	}
	d.Dungeons = resource.NewActiveDungeons(4)
	original := cfg.data
	cfg.data = &d
	s := &server{cfg: cfg}
	if err := s.initWorld(); err != nil {
		t.Fatal(err)
	}
	w := &s.dungeonWorkers
	if !w.Queue.Enqueue(3) {
		t.Fatal("enqueue")
	}
	w.NewRandom = random.New(12344).NewDungeon
	d.Dungeon.Times = nil
	defer s.cancelDungeons()
	timeout := time.After(10 * time.Second)
	for {
		if err := s.tickDungeons(t.Context(), game.Tick{Game: time.Unix(100, 0)}); err != nil {
			t.Fatal(err)
		}
		if s.dungeonBuilds[0] == nil && s.dungeonBuilds[1] == nil {
			break
		}
		select {
		case <-timeout:
			t.Fatal("generation timeout")
		case <-time.After(time.Millisecond):
		}
	}
	keys := d.Dungeons.Keys()
	if len(keys) != 1 || keys[0].Config != 3 || len(d.DungeonEntrances()) != 1 {
		t.Fatal(keys)
	}
	defs := d.Dungeons.NPCs(1, keys[0])
	if len(defs) != s.world.Usage().NPCs.Used {
		t.Fatal("definition/entity mismatch", len(defs), s.world.Usage())
	}
	kinds := map[string]int{}
	for _, n := range defs {
		kinds[n.TypeName()]++
	}
	for _, kind := range []string{"Warp", "Pilot", "BossBox", "StandEnemy"} {
		if kinds[kind] == 0 {
			t.Fatal("missing", kind, kinds)
		}
	}
	var box, enemy game.Handle[game.Object]
	for i := range defs {
		h, ok := s.world.Objects.ByNumber(i)
		n := s.world.NPC(h)
		if !ok || n == nil || n.Definition.Fields[1] != keys[0].Config || n.Definition.Fields[2] != keys[0].Sequence {
			t.Fatal("entity generation", i)
		}
		switch n.State.WhichType {
		case 41:
			box = h
			if n.Definition.Fields[20] != 1 || n.Definition.Name != d.NPCs[template].Name || n.Definition.Argument != "2|0,1538,15,18|200|" {
				t.Fatal("BossBox clone", n.Definition)
			}
		case 40:
			if n.Definition.Name == "阴影" {
				enemy = h
			}
		}
	}
	if kinds["BossBox"] != 1 || s.world.NPC(box) == nil || s.world.NPC(enemy) == nil {
		t.Fatal("fixed dungeon room", kinds)
	}
	before := s.world.NPC(enemy).State.BaseImageNumber
	if _, ok := s.world.HideNPC(enemy, 100, 1, 3); !ok || before == 0 {
		t.Fatal("boss hide")
	}
	s.world.TickNPCs(159, s.npcChange)
	if s.world.NPC(enemy).State.BaseImageNumber != 0 {
		t.Fatal("early recovery")
	}
	s.world.TickNPCs(160, s.npcChange)
	if s.world.NPC(enemy).State.BaseImageNumber != before || s.world.Objects.Appearance(enemy).Event != 2 {
		t.Fatal("boss recovery")
	}
	if !s.expireDungeons(time.Unix(7301, 0)) || len(d.Dungeons.Keys()) != 0 || s.world.Usage().Objects.Used != 0 || s.world.Usage().NPCs.Used != 0 || len(d.Maps) != len(original.Maps) || !maps.Equal(d.Warps, original.Warps) {
		t.Fatal("cleanup", s.world.Usage())
	}
	if d.NPCs[template] != original.NPCs[template] || s.world.NPC(box) != nil || s.world.NPC(enemy) != nil {
		t.Fatal("template or stale entity")
	}
}
