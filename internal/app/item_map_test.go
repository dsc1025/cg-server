package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"strings"
	"testing"
	"time"
)

func TestMapHintSectorBoundary(t *testing.T) {
	for _, tc := range [][3]int32{{408, 169, 1009}, {408, 170, 1010}, {-408, 169, 1013}, {-408, 170, 1012}, {169, -408, 1007}, {170, -408, 1008}} {
		if got := mapDirection(tc[0], tc[1]); got != tc[2] {
			t.Fatal(tc, got)
		}
	}
}

func TestMapCardExpiry(t *testing.T) {
	for _, handler := range []string{"ITEM_useMap", "IuMp"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.setup.Numbers = map[string]int32{"servernumber": 3}
		s.cfg.messages[1017], s.cfg.messages[1016] = "none", "foreign"
		s.cfg.messages[1002], s.cfg.messages[1350] = "expired", "lost %s"
		item := v.login.Items[8]
		item.Text[1] = "map"
		s.itemRoll = func(lo, hi int) int {
			t.Fatal("unexpected reroll")
			return lo
		}
		if result, out := use(100); result != handled || out != textPacket("Zd", "none") || v.login.Items[8] != item {
			t.Fatal(handler, result, out)
		}
		item.Fields[70], item.Fields[71], item.Fields[73] = 10, 11, 2
		if result, out := use(101); result != handled || out != textPacket("Zd", "foreign") || v.login.Items[8] != item {
			t.Fatal(handler, result, out)
		}
		item.Fields[73] = 3
		if result, out := use(102); result != handled || !strings.HasPrefix(out, textPacket("Zd", "expired")+textPacket("Zd", "lost map")+"rU ") || v.login.Items[8] != nil {
			t.Fatal(handler, result, out)
		}
	}
}

func TestShovelWindow(t *testing.T) {
	for _, name := range []string{"ITEM_useShovel", "IuSh"} {
		s, v, use := cardFixture(t, name)
		p := s.links[0]
		shovel := v.login.Items[8]
		item := &character.Item{Fields: [79]int32{0: 321, 3: 30, 9: 1, 63: 1}, Text: [13]string{1: "stone"}}
		if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
			l.Items[9] = item
			return true
		}) {
			t.Fatal("inventory")
		}
		s.cfg.messages[1274], s.cfg.messages[1272] = "bury %s %s %d %d", "dig %s %s %d %d"
		object := int32(v.presence.Object.Number())
		if result, out := use(100); result != handled || !strings.HasPrefix(out, "BZ ") || !p.entry.HasWindow(object, 370) {
			t.Fatal(name, result, out)
		}
		r := router{handlers: map[string]handler{"shovel_window": s.receiveShovelWindow}}
		send := func(seq int32) string {
			t.Helper()
			line := strings.TrimSuffix(Numbers("xD", 40, 30, seq, object, 1), "\n") + "9 \n"
			result, out := r.route(p.entry, p.owner, []byte(line), time.Unix(101, 0))
			if result != handled {
				t.Fatal(result)
			}
			return string(out)
		}
		if send(369) != "" || !p.entry.HasWindow(object, 370) || v.login.Items[9] != item {
			t.Fatal("unrelated window")
		}
		if !strings.Contains(send(370), Numbers("TFCu", 3)) || item.Fields[4]&4 == 0 || v.login.Items[9] != nil || len(s.world.GroundObjects()) != 1 {
			t.Fatal("bury")
		}
		if send(370) != "" || len(s.world.GroundObjects()) != 1 {
			t.Fatal("repeat")
		}
		if result, out := use(102); result != handled || !strings.Contains(out, "rU ") || v.login.Items[9] != item || item.Fields[4]&4 != 0 ||
			v.login.Items[8] != shovel || len(s.world.GroundObjects()) != 0 || p.entry.HasWindow(object, 370) {
			t.Fatal(name, result, out)
		}
	}
}
