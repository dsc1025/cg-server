package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func TestNPCWarp(t *testing.T) {
	for _, scenario := range []string{"missing", "consume", "invalid", "party", "fallback"} {
		t.Run(scenario, func(t *testing.T) {
			s, v, _ := cardFixture(t, "")
			p := s.links[0]
			arg := "0|2|45|34|0|123|1|1|0|0|0|0|0|7"
			if scenario == "invalid" {
				arg = strings.Replace(arg, "|45|", "|145|", 1)
			}
			if scenario == "missing" || scenario == "fallback" {
				arg = strings.Replace(arg, "123", "124", 1)
			}
			if scenario == "fallback" {
				arg = strings.Replace(arg, "|0|0|0|0|0|7", "|0|2|12|14|0|7", 1)
			}
			if scenario == "party" {
				q := s.links[3]
				v.walk.members[0], s.observer(q).walk.follower = q.entry.ID, true
			}
			s.cfg.data.NPCs = []resource.NPC{{Argument: arg, Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 20: 1}}}
			at := time.Unix(50, 0)
			count := s.world.SpawnNPCs(at, false, game.NPCFactory{})
			event := func(id int32) string {
				_, out := s.receiveWarp(request{entry: p.entry, now: at, fields: []string{"pg", protocol.Number(id), "1", protocol.Number(40), protocol.Number(30), "2"}})
				return string(out)
			}
			if event(10) != Numbers("EZ", 1, 0) {
				t.Fatal("static exit collision")
			}
			out := event(3)
			if scenario == "invalid" {
				if count != 0 || out != Numbers("EZ", 1, 0) || v.login.Items[8] == nil {
					t.Fatal("invalid destination")
				}
				return
			}
			if count != 1 || out != Numbers("EZ", 1, 1) {
				t.Fatal(count, out)
			}
			want := game.Cell{Floor: 1, X: 40, Y: 30}
			if scenario == "consume" {
				want = game.Cell{Floor: 2, X: 45, Y: 34}
				if event(3) != Numbers("EZ", 1, 0) {
					t.Fatal("replay")
				}
			} else if scenario == "fallback" {
				want = game.Cell{Floor: 2, X: 12, Y: 14}
			}
			if cell(p) != want || (v.login.Items[8] == nil) != (scenario == "consume") {
				t.Fatal(cell(p), v.login.Items[8])
			}
		})
	}
}

func TestNPCShip(t *testing.T) {
	r, _, _ := scriptFixture(t)
	ship := resource.Ship{Fields: [34]int32{0: 10, 2: 2, 3: 21, 4: 22, 18: 1, 19: 2, 20: 10, 21: 30, 22: 1, 23: 20, 24: 60}}
	r.cfg.data.Travel.Ships = map[int32]resource.Ship{10: ship}
	r.cfg.data.Travel.Harbors = map[int32]resource.Harbor{2: {Fields: [7]int32{0: 2, 2: 1, 3: 13, 4: 14}}}
	r.ships = map[int32]*game.Ship{10: game.NewShip(ship)}
	tick := func(sec int64) {
		r.now = time.Unix(sec, 0)
		r.tickShips(game.Tick{Game: r.now})
	}
	if r.action("shipchartake10,2") || !r.action("shipchartake10,1") || cell(r.p) != (game.Cell{Floor: 2, X: 21, Y: 22}) {
		t.Fatal("boarding")
	}
	tick(100)
	if r.action("shipchardown10") || r.action("shipchartake10,1") || r.ships[10].Seconds(100, 2, true) != 45 {
		t.Fatal("at sea")
	}
	tick(130)
	if r.ships[10].Docked() || r.ships[10].Seconds(130, 2, true) != 15 {
		t.Fatal("approach")
	}
	r.p.entry.Closing = true
	tick(145)
	if !r.ships[10].Docked() || r.action("shipchardown10") {
		t.Fatal("disconnected")
	}
	r.p.entry.Closing = false
	if r.ships[10].Seconds(145, 2, true) != 20 || !r.action("shipchardown10") || cell(r.p) != (game.Cell{Floor: 1, X: 13, Y: 14}) {
		t.Fatal("arrival")
	}
	tick(165)
	if r.action("shipchartake10,2") {
		t.Fatal("missed")
	}
	for _, sec := range []int64{225, 240, 250, 280, 295} {
		tick(sec)
	}
	if !r.action("shipchartake10,2") {
		t.Fatal("next departure")
	}
}

func TestNPCPilot(t *testing.T) {
	s, v, n, _ := shopFixture(t)
	n.State.WhichType = 42
	n.Definition.Argument = "1|2|3|123|100"
	run := func() string {
		r := eventRun{server: s, p: s.links[0], v: v, n: n, now: time.Unix(100, 0)}
		return r.pilot()
	}
	v.login.State.ItemLimit = 9
	s.cfg.messages[1215] = "full"
	if !strings.Contains(run(), "full") || v.login.Items[8].Fields[0] != 123 {
		t.Fatal("no space")
	}
	v.login.State.ItemLimit = 28
	if !strings.Contains(run(), "buy") || v.login.Items[8].Fields[0] != 100 || !strings.Contains(run(), "cost") {
		t.Fatal("exchange")
	}
}
