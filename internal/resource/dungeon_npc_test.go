package resource

import (
	"strings"
	"testing"
)

func TestDungeonNPCGeneration(t *testing.T) {
	for _, mode := range []int32{1, 6} {
		d, w := workerFixture()
		c := &d.Dungeon.Configs[0]
		c.Fields[94], c.Fields[95], c.Fields[97], c.Fields[98], c.Fields[99], c.Fields[114] = 100, mode, 9, 101, 100, 71
		d.NPCs = []NPC{
			{Type: 9, Fields: [22]int32{1: 100, 17: 3}, Argument: "1|20"},
			{Type: 8, Fields: [22]int32{1: 101, 19: 99, 20: 10, 21: 11}, Argument: "event"},
			{Type: 10, Fields: [22]int32{1: 770011}},
			{Type: 11, Fields: [22]int32{1: 770012}},
			{Type: 13, Fields: [22]int32{1: 770014}},
		}
		d.BaseNPCCount = len(d.NPCs)
		d.Travel.Bosses = map[int32]Boss{9: {Name: "Guide", Fields: [7]int32{9, 123, 4, 5, 6, 7}}}
		d.Items = &Items{}
		d.Maps[Location{0, 15201}] = &Map{ID: 15201, Width: 100, Height: 40, Tiles: make([]uint16, 4000), Objects: make([]uint16, 4000)}
		b := launchBuild(t, d, w, 0)
		if err := finishBuild(t, d, w, b); err != nil {
			t.Fatal(mode, err)
		}
		seen := map[string]bool{}
		for _, n := range d.Dungeons.NPCs(1, b.key) {
			if n.Fields[1] != 77 || n.Fields[2] != b.key.Sequence || n.Fields[19] != 0 || n.Fields[20] != 1 || n.Fields[21] != 0 {
				t.Fatal(n)
			}
			switch n.TypeName() {
			case "Pilot":
				if n.Name != "Guide" || n.Argument != "5|6|7|4|19010" {
					t.Fatal(n)
				}
			case "Event":
				if n.Argument != "event" || n.Fields[17] < 0 || n.Fields[17] > 7 {
					t.Fatal(n)
				}
			case "Warp":
				if strings.Contains(n.Argument, "|19010|1|1|") {
					seen["condition"] = true
				}
			case "StandEnemy":
				if n.Fields[17] != 3 || !strings.Contains(n.Argument, "1|20") || mode == 1 && !strings.Contains(n.Argument, "1,3,2,5|") || mode == 6 && !strings.HasSuffix(n.Argument, "|1|4|97,37|71|") {
					t.Fatal(n)
				}
			case "BossBox":
				if n.Argument != "2|0,42,1,2|71|" {
					t.Fatal(n)
				}
			}
			seen[n.TypeName()] = true
		}
		if !seen["condition"] || !seen["Pilot"] || !seen["Event"] || !seen["StandEnemy"] || seen["BossBox"] != (mode == 1) || d.NPCs[1].Fields[19] != 99 {
			t.Fatal(mode, seen)
		}
		if mode == 6 {
			mine := DungeonKey{0, 2}
			defs := d.Dungeons.NPCs(1, mine)
			if len(defs) != 3 || defs[2].TypeName() != "MineMaster" || defs[2].Fields[17] != 5 || defs[2].Argument != "1,4,97,37|1,4,1,1|0,42,1,2|1|" {
				t.Fatal(defs)
			}
		}
	}
}

func TestDungeonSpawnFailureCleanup(t *testing.T) {
	d, w := workerFixture()
	w.Spawn = func(keys []DungeonKey, now int32) bool { return false }
	b := launchBuild(t, d, w, 0)
	if finishBuild(t, d, w, b) == nil || len(d.Dungeons.Keys()) != 0 || len(d.Maps) != 2 || len(d.Warps) != 0 || d.EncounterIndex(77) != -1 {
		t.Fatal("partial instance")
	}
	for _, n := range d.NPCs {
		if n.Type >= 0 {
			t.Fatal(n)
		}
	}
	for _, r := range w.Slots.floors {
		if r != nil {
			t.Fatal("reservation retained")
		}
	}
}
