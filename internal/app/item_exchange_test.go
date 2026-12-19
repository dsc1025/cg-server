package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
)

func TestExchangeWeights(t *testing.T) {
	for _, tc := range []struct {
		text        string
		total, roll int
		id          int32
		ok          bool
	}{
		{"", 0, 0, 0, false},
		{"10", 0, 0, 0, false},
		{"2:40,0:41", 0, 0, 0, false},
		{"2:40,3:41", 5, 2, 40, true},
		{"2:40,3:41", 5, 3, 41, true},
		{"2:40,3", 5, 4, 0, false},
		{"1: +42suffix", 1, 1, 42, true},
		{"2147483647:40,1:41", -2147483648, 1, 40, true},
	} {
		draws := 0
		id, ok := exchangeTarget(tc.text, func(lo, hi int) int {
			draws++
			if lo != 1 || hi != tc.total {
				t.Fatal(tc, lo, hi)
			}
			return tc.roll
		})
		if id != tc.id || ok != tc.ok || draws > 1 || (draws == 0) != (tc.total == 0) {
			t.Fatal(tc, id, ok, draws)
		}
	}
}

func TestExchangeOriginalSlot(t *testing.T) {
	for _, handler := range []string{"ChangeItem", "ChIt"} {
		s, v, use := cardFixture(t, handler)
		l := &v.login
		l.State.ItemLimit = 9
		s.cfg.messages[1049] = "got %s"
		s.cfg.data.Items = &resource.Items{
			Index: map[int32]int{42: 0},
			Templates: []resource.Template{{
				Fields: [79]int32{0: 42, 3: 30, 59: 100},
				Text:   [13]string{"unknown", "reward"},
			}},
		}
		draws := 0
		s.itemRoll = func(lo, hi int) int {
			draws++
			if lo != 1 || draws > 2 || hi != [...]int{0, 5, 100}[draws] {
				t.Fatal(handler, lo, hi, draws)
			}
			return hi
		}
		old := v.presence.Items[0]
		card := l.Items[8]
		card.Text[3] = "1:42" + strings.Repeat("x", 28)
		if result, out := use(100); result != failed || out != "" || draws != 0 || l.Items[8] != card {
			t.Fatal(handler, "invalid text", result, out)
		}
		card.Text[3] = "2:41,3:42"
		result, out := use(101)
		reward := l.Items[8]
		if result != handled || draws != 2 || reward == nil || reward == card || reward.Fields[0] != 42 ||
			strings.Count(out, "rU ") != 2 || !strings.HasSuffix(out, textPacket("Zd", "got reward")) || len(v.presence.Items) != 1 {
			t.Fatal(handler, result, out, draws)
		}
		if _, live := s.world.Item(old); live {
			t.Fatal("old handle")
		}
		if owned, live := s.world.Item(v.presence.Items[0]); !live || owned.Item != reward || owned.Slot != 8 || owned.Owner != v.presence.Actor {
			t.Fatal("reward ownership")
		}
	}
}

func TestExchangeMissingProduct(t *testing.T) {
	s, v, use := cardFixture(t, "ChIt")
	draws := 0
	s.itemRoll = func(lo, hi int) int {
		draws++
		return lo
	}
	v.login.Items[8].Text[3] = "1:42"
	if result, out := use(100); result != handled || draws != 1 || v.login.Items[8] != nil || len(v.presence.Items) != 0 ||
		out != textPacket("rU", "8|||||||||||||") {
		t.Fatal(result, out, draws)
	}
}

func TestWarpItemRollback(t *testing.T) {
	s, v, use := cardFixture(t, "IuWr")
	p, q := s.links[0], s.links[3]
	w := s.observer(q)
	v.walk.members[0], w.walk.follower = q.entry.ID, true
	oldP, oldQ := cell(p), cell(q)
	dest := game.Cell{Floor: 2, X: 45, Y: 34}
	item := v.login.Items[8]
	item.Fields[9], item.Fields[16] = 1, 1
	item.Text[3] = "0|2|45|34"
	v.login.State.Penalty = 6
	if result, out := use(100); result != handled || out != "" || cell(p) != oldP || cell(q) != oldQ || len(s.world.Objects.At(dest)) != 0 ||
		v.login.Items[8] != item || v.walk.sequence != 256 || w.walk.sequence != 256 {
		t.Fatal("commit failure", result, out, cell(p), cell(q))
	}
	v.login.State.Penalty = 0
	item.Text[7] = "ITEM_useWarp"
	if result, out := use(101); result != handled || !strings.Contains(out, periodicStatus(&v.login)) || cell(p) != dest || cell(q) != dest ||
		v.login.Items[8] != nil || len(s.world.Objects.At(dest)) != 2 {
		t.Fatal("retry", result, out, cell(p), cell(q))
	}
}
