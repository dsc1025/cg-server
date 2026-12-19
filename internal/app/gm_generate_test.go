package app

import (
	"strings"
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMAutoItemAndMarks(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	s.cfg.messages[587] = "generated %s"
	s.cfg.data.Items = &resource.Items{Auto: map[int32]resource.AutoItem{42: {Name: "长剑", Fields: [15]int32{42, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 0, 3, 55, 1}}}}
	rolls := 0
	s.itemRoll = func(lo, hi int) int {
		if lo != 10 || hi != 13 {
			t.Fatal(lo, hi)
		}
		rolls++
		return hi
	}
	for _, cmd := range []string{"addautoitem 42 0", "addautoitem 43 1", "addautoitem 42 2 x", "defaultitem 7", "defaultitem 28"} {
		if got := send("[" + cmd + "]"); !strings.Contains(got, "failed") {
			t.Fatal(cmd, got)
		}
	}
	got := send("[addautoitem 42 2]")
	l := &v.login
	item := l.Items[9]
	if rolls != 5 || item == nil || item.Fields[0] != 99 || item.Fields[1] != 55 || item.Fields[7] != 10 || item.Fields[70] != 2 || item.Fields[13] != 13 || item.Fields[18] != 13 || item.Text[6] != "ITEM_DeleteTimeWatched" || !strings.HasSuffix(got, textPacket("Zd", "generated 长剑")) {
		t.Fatal(got, item)
	}
	l.State.ItemLimit = 10
	if got := send("[addautoitem 42 2]"); got != textPacket("Zd", "GM command failed: item not granted.") || len(v.presence.Items) != 2 {
		t.Fatal(got)
	}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool { l.Items[7] = new(character.Item); return true }) {
		t.Fatal("setup")
	}
	for _, i := range []int{7, 8, 9} {
		l.Items[i].Mark("记号", "a")
	}
	if got := send("[defaultitem 8]"); strings.Count(got, "rU ") != 1 || l.Items[8].Text[2] != "" || item.Text[2] == "" {
		t.Fatal(got)
	}
	if got := send("[defaultitem all]"); strings.Count(got, "rU ") != 2 || item.Text[4] != "" || item.Fields[4]&3 != 0 || l.Items[7].Text[2] == "" || item.Fields[13] != 13 {
		t.Fatal(got)
	}
}

func TestGMRandomItems(t *testing.T) {
	s, v, send := gmAssetFixture(t)
	s.cfg.messages[1212] = "received %s"
	s.cfg.data.Items = &resource.Items{Index: map[int32]int{123: 0}, Templates: []resource.Template{{Fields: [79]int32{0: 123, 3: 30, 9: 1, 10: 1, 59: 100}, Text: [13]string{"unknown", "reward"}}, {}, {}}}
	v.login.State.ItemLimit = 11
	draws := 0
	s.itemRoll = func(lo, hi int) int {
		if lo == 0 && hi == 2 {
			draws++
			return 0
		}
		return lo
	}
	if got := send("[addranditem]"); got != textPacket("Zd", "Random items granted: 0.") || draws != 100 {
		t.Fatal(got, draws)
	}
	draws = 0
	s.itemRoll = func(lo, hi int) int {
		if lo == 0 && hi == 2 {
			draws++
			return draws
		}
		return lo
	}
	got := send("[addranditem]")
	if !strings.HasSuffix(got, textPacket("Zd", "Random items granted: 2.")) || draws != 2 || v.login.Items[9].Fields[0] != 123 || v.login.Items[10].Fields[0] != 123 {
		t.Fatal(got, draws)
	}
	if send("[addranditem]") != textPacket("Zd", "Random items granted: 0.") || draws != 2 {
		t.Fatal("full bag")
	}
	if send("[addranditem x]") != textPacket("Zd", "GM command failed: unexpected arguments.") {
		t.Fatal("args")
	}
}
