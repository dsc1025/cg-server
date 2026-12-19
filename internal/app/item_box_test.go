package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strconv"
	"strings"
	"testing"
	"time"
)

func TestBoxEncounterRoute(t *testing.T) {
	for _, tc := range []struct{ id, special int32 }{{18002, 612}, {18004, 611}} {
		s, v, _ := cardFixture(t, "IBuK")
		setupBattleWaves(s)
		v.trial = 8
		s.cfg.messages[842] = "trap"
		d := s.cfg.data
		special := d.Encounters[1]
		special[0] = tc.special
		d.Encounters = append(d.Encounters, special)
		p := s.links[0]
		key := v.login.Items[8]
		key.Fields[3], key.Text[3] = 28, strconv.Itoa(int(tc.id))
		h, ok := s.world.PlaceBox(frontCell(p, v), &character.Item{Fields: [79]int32{0: tc.id, 3: 27}}, 100)
		if !ok {
			t.Fatal("box")
		}
		at := time.Unix(101, 123456000)
		result, out := s.route.route(p.entry, p.owner, []byte(Numbers("Ak", 40, 30, 8, 0)), at)
		if result != handled || !strings.Contains(string(out), textPacket("Zd", "trap")) || key.Fields[9] != 1 || s.world.GroundActive(h) {
			t.Fatal(tc, result, string(out))
		}
		b, ok := s.world.Battle(v.battle)
		if !ok || !v.walk.battle || b.Microseconds != 123456 || b.AtPosition(10) == nil || b.NextWave != -1 {
			t.Fatal(tc, "trap encounter", ok, v.walk.battle)
		}
	}
}

func TestBoxKeyActivation(t *testing.T) {
	for _, handler := range []string{"ITEMBOX_useKey", "IBuK"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[841], s.cfg.messages[843] = "wrong", "missing"
		s.cfg.messages[838], s.cfg.messages[839] = "opened", "%d gold"
		draws := 0
		s.itemRoll = func(lo, hi int) int {
			draws++
			return lo
		}
		key := v.login.Items[8]
		key.Fields[3], key.Text[3] = 28, "18002"
		if result, out := use(100); result != handled || out != textPacket("Zd", "missing") || key.Fields[9] != 2 || draws != 0 {
			t.Fatal(handler, "no box", out)
		}
		box := &character.Item{Fields: [79]int32{0: 18001, 3: 27}}
		h, ok := s.world.PlaceBox(frontCell(s.links[0], v), box, 100)
		if !ok {
			t.Fatal("place box")
		}
		if result, out := use(101); result != handled || out != textPacket("Zd", "wrong") || !s.world.GroundActive(h) || key.Fields[9] != 2 || draws != 0 {
			t.Fatal(handler, "wrong key", out)
		}
		key.Text[3] = "18002,18001suffix"
		result, out := use(102)
		if result != handled || !strings.Contains(out, textPacket("Zd", "1 gold")) || v.login.State.Gold != 1 || s.world.GroundActive(h) || key.Fields[9] != 1 || draws == 0 {
			t.Fatal(handler, "missing loot template", result, out, draws)
		}
		before := draws
		if result, out := use(103); result != handled || out != textPacket("Zd", "missing") || draws != before || key.Fields[9] != 1 || v.login.State.Gold != 1 {
			t.Fatal(handler, "repeat", out)
		}
	}
}

func TestBoxRewardCapacity(t *testing.T) {
	for _, quantity := range []int32{1, 2} {
		s, v, use := cardFixture(t, "IBuK")
		p, q := s.links[0], s.links[3]
		member := s.observer(q)
		v.walk.members[0], member.walk.follower = q.entry.ID, true
		member.login.Items = make([]*character.Item, 28)
		member.login.State.ItemLimit = 28
		s.cfg.data.Items = &resource.Items{
			Index:     map[int32]int{18983: 0},
			Templates: []resource.Template{{Fields: [79]int32{0: 18983, 3: 30}}},
		}
		s.cfg.messages[839], s.cfg.messages[506] = "%d gold", "got %s"
		key := v.login.Items[8]
		key.Fields[3], key.Fields[9], key.Text[3] = 28, quantity, "18001"
		if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
			l.Items[10] = &character.Item{}
			return true
		}) {
			t.Fatal("reserve item")
		}
		box := &character.Item{Fields: [79]int32{0: 18001, 3: 27}}
		h, ok := s.world.PlaceBox(frontCell(p, v), box, 100)
		if !ok || s.world.FreeItemSlots() != 0 {
			t.Fatal("full item pool")
		}
		s.itemRoll = func(lo, hi int) int { return hi + 1 }
		if result, out := use(100); result != failed || out != "" || !s.world.GroundActive(h) ||
			v.login.Items[8] != key || key.Fields[9] != quantity || s.world.FreeItemSlots() != 0 {
			t.Fatal("invalid encounter roll", result, out)
		}
		s.itemRoll = func(lo, hi int) int { return lo }
		if result, out := use(101); result != handled || s.world.GroundActive(h) || s.world.FreeItemSlots() != 1 ||
			member.login.State.Gold != 1 || member.login.Items[8] != nil || v.login.Items[9] != nil {
			t.Fatal("party reward", quantity, result, out, member.login.State.Gold)
		}
		if quantity == 1 {
			if reward := v.login.Items[8]; reward == nil || reward.Fields[0] != 18983 || v.login.State.Gold != 0 {
				t.Fatal("last key should free one item number")
			}
		} else if v.login.Items[8] != key || key.Fields[9] != 1 || v.login.State.Gold != 1 {
			t.Fatal("box number reused before release")
		}
	}
}

func TestBoxUseFunction(t *testing.T) {
	for _, handler := range []string{"ITEMBOX_usefunc", "IBuf"} {
		s, v, use := cardFixture(t, handler)
		item := v.login.Items[8]
		item.Fields[3] = 27
		s.itemRoll = func(lo, hi int) int {
			t.Fatal("unexpected loot draw")
			return lo
		}
		if result, out := use(100); result != handled || out != "" || v.login.Items[8] != item || item.Fields[9] != 2 {
			t.Fatal(handler, result, out)
		}
	}
}

func TestMasterKeyActivation(t *testing.T) {
	for _, handler := range []string{"ITEM_useMasterKey", "IuMK"} {
		s, v, use := cardFixture(t, handler)
		s.cfg.messages[1022], s.cfg.messages[1023] = "full", "empty"
		s.cfg.messages[1024], s.cfg.messages[1025] = "failed", "created"
		master := v.login.Items[8]
		master.Text[3] = "18001,18002"
		if result, out := use(100); result != handled || out != textPacket("Zd", "empty") {
			t.Fatal(handler, out)
		}
		master.Fields[70], v.login.State.ItemLimit = 3, 9
		if result, out := use(101); result != handled || out != textPacket("Zd", "full") || master.Fields[70] != 3 {
			t.Fatal(handler, out)
		}
		v.login.State.ItemLimit = 28
		draws := 0
		s.itemRoll = func(lo, hi int) int {
			draws++
			return lo
		}
		s.cfg.data.Items = &resource.Items{Index: map[int32]int{0x4aaf: 0}, Templates: []resource.Template{{Fields: [79]int32{0: 0x4aaf, 3: 28}}}}
		for i := 0; i < 2; i++ {
			result, out := use(102)
			key := v.login.Items[9+i]
			if result != handled || !strings.HasSuffix(out, textPacket("Zd", "created")) || key == nil || key.Text[3] != master.Text[3] || master.Fields[70] != int32(2-i) {
				t.Fatal(handler, out, key)
			}
		}
		if result, out := use(103); result != handled || out != textPacket("Zd", "failed") || draws != 2 || master.Fields[70] != 1 || v.login.Items[11] != nil {
			t.Fatal(handler, "pool full", result, out, draws)
		}
	}
}
