package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/random"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
	"testing"
	"time"
)

func checkNPCSpawn(t *testing.T, cfg settings) {
	s := &server{cfg: cfg}
	if err := s.initWorld(); err != nil {
		t.Fatal(err)
	}
	rng := random.New(1)
	factory := game.NPCFactory{Config: cfg.primary, Roll: func(lo, hi int) int { return int(rng.Battle.Between(int32(lo), int32(hi))) }}
	now := time.Unix(1800000000, 0)
	count := s.world.SpawnNPCs(now, false, factory)
	u := s.world.Usage()
	if count != 4848 || count != u.Objects.Used || count != u.NPCs.Used || u.Items.Used != 846 {
		t.Fatal(count, u)
	}
	batch := &server{cfg: cfg}
	if err := batch.initWorld(); err != nil {
		t.Fatal(err)
	}
	rng = random.New(1)
	for total := 0; total < count; {
		added := batch.world.SpawnNPCs(now, true, factory)
		if added < 1 || added > 500 {
			t.Fatal("batch", total, added)
		}
		total += added
	}
	if batch.world.Usage() != u {
		t.Fatal("batch usage", batch.world.Usage(), u)
	}
	layout := cfg.setup.Numbers
	base := int(layout["fdnum"] + layout["dummynum"] + layout["petnum"])
	visible, hidden, hall := map[string]int{}, map[string]int{}, 0
	for number, seen := 0, 0; seen < count; number++ {
		if number >= u.Objects.Capacity {
			t.Fatal("missing objects", seen)
		}
		h, ok := s.world.Objects.ByNumber(number)
		if !ok {
			continue
		}
		n := s.world.NPC(h)
		o, _ := s.world.Objects.Get(h)
		bh, _ := batch.world.Objects.ByNumber(number)
		bn := batch.world.NPC(bh)
		bo, _ := batch.world.Objects.Get(bh)
		if n == nil || bn == nil || *n.Definition != *bn.Definition || o != bo || number != seen ||
			int(o.Fields[1]) != base+seen || n.State.WhichType != n.Definition.FixedKind() {
			t.Fatal(number, seen, o)
		}
		c := o.Cell()
		if n.State.WhichType != 45 && point(c) != n.Definition.Position() {
			t.Fatal(number, c, n.Definition.Position())
		}
		name := n.Definition.TypeName()
		a := s.world.Objects.Appearance(h)
		if a.Event != 0 {
			bounds := [6]int32{c.Map, c.Floor, c.X, c.Y, c.X + 1, c.Y + 1}
			for _, project := range []bool{false, true} {
				region, err := s.readRegion(bounds, project)
				if err != nil || len(region.layers[2]) != 1 || region.layers[2][0]&15 != uint16(a.Event) {
					t.Fatal("event", number, c, a.Event, region.layers[2], err)
				}
			}
		}
		rec, err := s.objectRecord(h)
		if err != nil {
			t.Fatal(number, err)
		}
		if rec == "" {
			hidden[name]++
		} else {
			visible[name]++
		}
		if c.Map == 0 && c.Floor == 11015 {
			hall++
			packet, err := s.visiblePlayers(game.Recipient{Scene: session.Scene{Floor: c.Floor}, X: c.X, Y: c.Y})
			if err != nil || name != "Event" || rec != "" && !strings.Contains(packet, protocol.Escape(rec)) {
				t.Fatal(c, name, packet, err)
			}
		}
		seen++
	}
	t.Log("spawned", count, "visible", visible, "hidden", hidden, "hall", hall, "stock", u.Items.Used)
	for name, want := range map[string]int{"Warp": 48, "Event": 4131, "StandEnemy": 347, "Pilot": 1, "MineMaster": 1, "HouseMaster": 37, "HouseWarp2": 43, "Itemshop2": 240, "BossBox": 0} {
		if got := visible[name] + hidden[name]; got != want {
			t.Errorf("%s spawned %d, want %d", name, got, want)
		}
	}
	if hall != 5 || s.world.SpawnNPCs(now, false, factory) != 0 {
		t.Fatal("hall or duplicate spawn", hall)
	}
	for i := 1; i <= 5; i++ {
		if s.world.SpawnNPCs(now.Add(time.Duration(i)*time.Second), false, factory) != 1 {
			t.Fatal("multi-instance definition", i)
		}
		h, _ := s.world.Objects.ByNumber(count)
		if n := s.world.NPC(h); n == nil || n.Definition.Fields[1] != 1102538 {
			t.Fatal("unexpected duplicate", count)
		}
		count++
	}
	if s.world.SpawnNPCs(now.Add(6*time.Second), false, factory) != 0 {
		t.Fatal("spawn limit")
	}
	for i := range count {
		h, _ := s.world.Objects.ByNumber(i)
		if !s.world.ReleaseNPC(h) || s.world.NPC(h) != nil {
			t.Fatal("release", i)
		}
	}
	if usage := s.world.Usage(); usage.Objects.Used != 0 || usage.NPCs.Used != 0 || usage.Items.Used != 0 {
		t.Fatal(usage)
	}
}
