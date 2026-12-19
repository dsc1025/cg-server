package app

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestIncensePartyLeader(t *testing.T) {
	s, v, use := cardFixture(t, "IuTh")
	p, q := s.links[0], s.links[3]
	leader := s.observer(q)
	v.walk.follower = true
	leader.walk.members[0] = p.entry.ID
	s.cfg.primary = config.Primary{"tohelosopt": "0"}
	s.cfg.messages[533] = "%s %s %s"
	item := v.login.Items[8]
	item.Text[1] = "incense"
	item.Fields[45], item.Fields[46], item.Fields[47] = 7, 100, 45
	s.itemRoll = func(lo, hi int) int { return hi }
	result, out := use(100)
	want := textPacket("Zd", v.login.State.Name+" "+leader.login.State.Name+" incense")
	if result != handled || !strings.HasPrefix(out, want) || item.Fields[9] != 1 || v.area.Override8A4 != 0 ||
		leader.area.Override8A4 != 90 || leader.area.Override89C != 45 || leader.area.Override8A0 != 0 {
		t.Fatal(result, out, v.area, leader.area)
	}
}

func TestIncenseActivation(t *testing.T) {
	for _, tc := range []struct {
		handler       string
		inverse, cash bool
	}{
		{"ITEM_useTohelos", false, false}, {"IuTh", false, false},
		{"ITEM_useInverseTohelos", true, false}, {"IuIT", true, false},
		{"ITEM_useCashTohelos", false, true}, {"ITEM_useCashInTohelos", true, true},
	} {
		s, v, use := cardFixture(t, tc.handler)
		s.cfg.primary = config.Primary{"tohelosopt": "1", "tohelosmap": "100,300"}
		s.cfg.messages[532], s.cfg.messages[534], s.cfg.messages[1339] = "used %s", "blocked", "expired"
		s.cfg.data.Encounters = []resource.Encounter{{3: 1, 6: 99, 7: 99, 8: 12, 9: 18}}
		v.area.Previous, v.area.Transition = 8, 3
		item := v.login.Items[8]
		item.Text[1] = "incense"
		item.Fields[45], item.Fields[46], item.Fields[47] = 7, 1, 60
		if tc.inverse {
			item.Fields[45] = 8
		}
		draws, walkDraws := 0, 0
		s.itemRoll = func(lo, hi int) int {
			if lo == 0 && hi == 9999 {
				walkDraws++
				return 9999
			}
			if lo != 0 || hi != 20 {
				t.Fatal(lo, hi)
			}
			draws++
			return 10
		}
		if !tc.cash {
			if result, out := use(100); result != handled || out != textPacket("Zd", "blocked") || draws != 0 || item.Fields[9] != 2 || v.area.Override8A4 != 0 {
				t.Fatal(tc, "restricted", out)
			}
			s.cfg.primary["tohelosopt"] = "-1"
		}
		result, out := use(101)
		rate, inverse := int32(60), int32(0)
		values := [2]int32{12, 18}
		if tc.inverse {
			rate, inverse, values = 0, 60, [2]int32{60, 60}
		}
		change, inventory := strings.Index(out, "OaHi "), strings.Index(out, "rU ")
		if result != handled || !strings.HasPrefix(out, textPacket("Zd", "used incense")) || change < 0 || inventory < 0 || (change < inventory) != tc.cash ||
			v.area.Values != values || v.area.Override89C != rate || v.area.Override8A0 != inverse || v.area.Override8A4 != 1 ||
			v.area.Previous != 8 || v.area.Transition != 3 || draws != 1 || item.Fields[9] != 1 {
			t.Fatal(tc, result, out, v.area)
		}
		s.cfg.primary["tohelosmap"], s.cfg.primary["tohelosopt"] = "1", "1"
		if result, out := use(102); result != handled || strings.Contains(out, "OaHi ") || draws != 2 || v.login.Items[8] != nil || v.area.Override8A4 != 1 {
			t.Fatal(tc, "repeat", out)
		}
		if !s.stepPlayer(s.links[0], v, 2) || v.area.Override8A4 != 0 || v.area.Override89C != 0 || v.area.Override8A0 != 0 || v.area.Values != [2]int32{12, 18} {
			t.Fatal(tc, "expire", v.area)
		}
		if draws != 2 || walkDraws != 1 || v.walk.battle {
			t.Fatal(tc, draws, walkDraws)
		}
	}
}
