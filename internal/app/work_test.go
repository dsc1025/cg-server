package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func TestItemStampPacket(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	p := s.links[0]
	s.cfg.messages[1063], s.cfg.messages[1064] = "%s-%s", "removed"
	r := router{handlers: map[string]handler{"item_stamp": s.receiveItemStamp}}
	send := func(tool int32) string {
		t.Helper()
		result, reply := r.route(p.entry, p.owner, []byte(Numbers("BG", 8, tool)), time.Unix(100, 0))
		if result != handled {
			t.Fatal(result)
		}
		return string(reply)
	}
	tool := &character.Item{Fields: [79]int32{1: 26569, 9: 1}}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items[9] = tool
		return true
	}) {
		t.Fatal("tool")
	}
	item := v.login.Items[8]
	if send(9) != "" {
		t.Fatal("stackable")
	}
	item.Fields[9], item.Fields[10], item.Fields[3] = 1, 1, 47
	if send(9) != "" {
		t.Fatal("type 47")
	}
	item.Fields[3], item.Text[1] = 30, "target"
	item.Mark("engraved", v.login.State.CDKey)
	if send(9) != "" || item.Text[2] != "engraved" {
		t.Fatal("overwrote engraving")
	}
	item.Mark("", "")
	if send(8) != "" || send(10) != "" {
		t.Fatal("invalid tool")
	}
	a := &v.login.State
	if out := send(9); !strings.HasPrefix(out, textPacket("Zd", "target-"+a.Name)+"rU ") ||
		item.Text[2] != a.Name || item.Text[4] != a.CDKey || item.Fields[4]&3 != 2 {
		t.Fatal("stamp", out)
	}
	if out := send(9); !strings.HasPrefix(out, textPacket("Zd", "removed")+"rU ") ||
		item.Text[2] != "" || item.Text[4] != "" || item.Fields[4]&3 != 0 || v.login.Items[9] != tool || tool.Fields[9] != 1 {
		t.Fatal("remove stamp", out)
	}
}

func TestItemWorkChecks(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	l := &v.login
	l.Skills = []character.Skill{{Level: 1}}
	item := l.Items[8]
	item.Fields[65] = 1
	w := workRequest{target: 8, level: 1, tech: &resource.Tech{}, def: &resource.Skill{}, view: inventoryView{s.cfg, l, 100}}
	rejected := func(id int32) {
		t.Helper()
		s.cfg.messages[id] = "reason"
		before, fp := *item, l.State.ForcePoint
		out, ok := s.itemWork(v, &w)
		if !ok || out != textPacket("Zd", "reason")+w.result(false, "0|0|0|0|0|0|0") ||
			*item != before || l.State.ForcePoint != fp {
			t.Fatal(id, out)
		}
		delete(s.cfg.messages, id)
	}
	w.tech.Text[1] = "TECH_JudgeItem"
	rejected(767)
	w.tech.Text[1], w.tech.Text[2] = "TECH_RepairItem", "1"
	item.Fields[63] = 0
	rejected(771)
	item.Fields[63], item.Fields[3] = 1, 15
	rejected(772)
	if s.world.ArmorRepairFallback(1) {
		t.Fatal("accessory accepted as armor")
	}
	item.Fields[3] = 2
	rejected(773)
	item.Fields[3] = 1
	if !s.world.ArmorRepairFallback(1) {
		t.Fatal("missing runtime item")
	}
	rejected(775)
	item.Fields[3] = 8
	item.Fields[65] = item.Fields[13]
	rejected(774)
	w.tech.Text[1] = "TECH_MarkItem"
	l.State.ForcePoint = 20
	rejected(770)
	item.Fields[10], item.Fields[63] = 1, 0
	rejected(769)
	item.Fields[63], item.Fields[4], item.Text[2], item.Text[4] = 1, 1, "old", "other"
	rejected(768)
	item.Text[4] = l.State.CDKey
	for i, mark := range []string{"new", ""} {
		w.argument = mark
		out, ok := s.itemWork(v, &w)
		if !ok || item.Text[2] != mark || item.Fields[4]&3 != int32(1-i) || l.State.ForcePoint != int32(10-10*i) ||
			!strings.Contains(out, w.result(true, "0|0|0|0|0|0|0")) {
			t.Fatal(mark, out)
		}
	}
}

func TestProductionFailureSettlement(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	l := &v.login
	l.Skills = []character.Skill{{ID: 200, Level: 1}}
	l.State.Recipes[0] = 1 << 1
	c := s.cfg.data.Crafting
	c.RecipeIndex = map[int32]int{1: 0}
	c.Recipes = []resource.Recipe{{Fields: [14]int32{1, 10, 200, 1, 11}}}
	s.cfg.data.Items = &resource.Items{Index: map[int32]int{10: 0, 11: 1}, Templates: []resource.Template{{Fields: [79]int32{11: 1}}, {}}}
	w := workRequest{level: 1, def: &resource.Skill{Fields: [18]int32{16: -1}}, view: inventoryView{s.cfg, l, 100}}
	for _, tc := range []struct {
		arg       string
		skill, fp int32
		remaining int32
		settled   bool
	}{
		{"2", 200, 20, 20, true},
		{"1", 201, 20, 0, true},
		{"1|8", 200, 20, 0, true},
		{"1|8", 200, 19, 19, false},
	} {
		w.argument, l.Skills[0].ID, l.State.ForcePoint = tc.arg, tc.skill, tc.fp
		out, ok := s.produce(v, &w)
		if !ok || strings.Contains(out, "aPc ") != tc.settled || !strings.Contains(out, "JgO ") ||
			l.State.ForcePoint != tc.remaining || l.Items[8].Fields[9] != 2 || l.Skills[0].Experience != 0 {
			t.Fatal(tc, out, l.State.ForcePoint)
		}
	}
	l.State.ForcePoint = 20
	l.Items[8].Fields[0] = 11
	for i := 9; i < len(l.Items); i++ {
		l.Items[i] = &character.Item{}
	}
	s.cfg.messages[1273] = "full"
	w.argument = "1|8"
	out, ok := s.produce(v, &w)
	if !ok || !strings.Contains(out, "full") || strings.Contains(out, "aPc ") ||
		l.State.ForcePoint != 20 || l.Items[8].Fields[9] != 2 || l.Skills[0].Experience != 0 {
		t.Fatal("full inventory", out)
	}
}

func TestProductionSettlement(t *testing.T) {
	s, v, _ := cardFixture(t, "")
	s.itemRoll = func(_, max int) int { return max }
	l := &v.login
	l.Skills = []character.Skill{{ID: 200, Level: 1}}
	l.State.Recipes[0] = 2
	l.Items[8].Fields[0] = 11
	d := s.cfg.data
	d.Crafting.RecipeIndex = map[int32]int{1: 0}
	d.Crafting.Recipes = []resource.Recipe{{Fields: [14]int32{1, 10, 200, 1, 11, 9: 3}}}
	d.Items = &resource.Items{Index: map[int32]int{10: 0, 11: 1}, Templates: []resource.Template{{Fields: [79]int32{0: 10, 11: 1}}, {Fields: [79]int32{0: 11}}}}
	w := workRequest{argument: "1|8", level: 1, def: &resource.Skill{Fields: [18]int32{16: -1}}, view: inventoryView{s.cfg, l, 100}}
	run := func() string {
		t.Helper()
		l.State.ForcePoint = 20
		var out string
		if !s.world.EditAssets(v.presence, l, func(*character.Login) bool {
			var ok bool
			out, ok = s.produce(v, &w)
			return ok
		}) {
			t.Fatal("production rollback")
		}
		return out
	}
	if out := run(); !strings.Contains(out, "JgO 0 ") || l.Items[8].Fields[9] != 2 || l.Items[9] != nil || l.State.ForcePoint != 0 {
		t.Fatal("short materials", out)
	}
	d.Crafting.Recipes[0].Fields[9] = 1
	if out := run(); !strings.Contains(out, "JgO 1 ") || l.Items[8].Fields[9] != 1 || l.Items[9] == nil || l.Items[9].Fields[0] != 10 || l.State.ForcePoint != 0 || len(v.presence.Items) != 2 {
		t.Fatal("product", out)
	}
}

func TestProductionSlots(t *testing.T) {
	s := &server{}
	s.cfg.data = &resource.Data{Items: &resource.Items{Index: map[int32]int{11: 0}, Templates: []resource.Template{{}}}}
	v := &player{}
	l := &v.login
	l.Items = make([]*character.Item, 28)
	l.State.ItemLimit = 28
	for slot := 8; slot < 28; slot++ {
		l.Items[slot] = &character.Item{Fields: [79]int32{0: 11, 9: 3, 63: 1}}
	}
	f := [14]int32{4: 11, 5: 11, 9: 2, 10: 3}
	if _, _, _, ok := s.ingredients(v, f, []string{"8", "8"}); ok {
		t.Fatal("duplicate ingredient")
	}
	used, extra, dest, ok := s.ingredients(v, f, []string{"8", "9"})
	if !ok || len(used) != 2 || extra != -1 || dest != 9 {
		t.Fatal(used, extra, dest)
	}
	f[10] = 2
	if _, _, dest, ok := s.ingredients(v, f, []string{"8", "9"}); !ok || dest != -1 {
		t.Fatal("full inventory")
	}
	l.State.Recipes[63] = -2147483648
	if !knowsRecipe(&l.State, 2047) || knowsRecipe(&l.State, -1) || knowsRecipe(&l.State, 2048) {
		t.Fatal("recipe bits")
	}
}

func TestCookingBonus(t *testing.T) {
	l := &character.Login{Items: make([]*character.Item, 9)}
	for _, slot := range []int{1, 7, 8} {
		l.Items[slot] = &character.Item{Fields: [79]int32{0: 0x48c4}}
	}
	l.Items[0] = &character.Item{Fields: [79]int32{0: 0x48c5}}
	product := &character.Item{}
	product.Text[3] = "  FP30 other"
	if applyCookingBonus(l, product) != 1 || product.Text[3] != "FP40" || l.Items[1] != nil || l.Items[7] == nil {
		t.Fatal("first equipped bonus")
	}
	product.Text[3] = "HP20 FP30"
	if applyCookingBonus(l, product) != 7 || product.Text[3] != "HP20 FP30" || l.Items[7] != nil {
		t.Fatal("non-FP product")
	}
	if applyCookingBonus(l, product) != -1 || l.Items[0] == nil || l.Items[8] == nil {
		t.Fatal("discount equipment or bag item consumed")
	}
}

func TestWorkStatus(t *testing.T) {
	l := &character.Login{}
	l.State.ForcePoint, l.State.Fame = 15, 99
	l.Status.Modifiers[13], l.Status.Modifiers[15] = 21, 32
	gain := character.SkillGain{Bonuses: [3]int32{1, 0, 2}}
	want := maskedNumbers("aPc", 0x401408, 15, 21, 32, 99) + maskedNumbers("aPc", 0x1400, 21, 32)
	if got := workStatus(l, gain, true); got != want {
		t.Fatal(got)
	}
	if got := workStatus(l, character.SkillGain{}, false); got != maskedNumbers("aPc", 8, 15) {
		t.Fatal(got)
	}
}

func TestBoxDraws(t *testing.T) {
	draws := 0
	s := &server{itemRoll: func(low, high int) int {
		draws++
		return low
	}}
	ids := s.boxCandidates(18002, 1, 0)
	if len(ids) != 10 || ids[0] != 18983 || ids[4] != 18983 || ids[5] != -1 || draws != 15 {
		t.Fatal(ids, draws)
	}
	draws = 0
	id, gold := s.boxSelect([]int32{-1, 2, 3}, 2)
	if id != 18983 || gold != 200 || draws != 8 {
		t.Fatal(id, gold, draws)
	}
}

func TestMapDirections(t *testing.T) {
	a := &character.State{Floor: 200}
	p := resource.Point{Location: resource.Location{Floor: 200}}
	for _, test := range [][3]int{{99, 0, 1014}, {100, 0, 1009}, {-100, 0, 1013}, {0, 100, 1011}, {0, -100, 1007}} {
		p.X, p.Y = test[0], test[1]
		if got := mapHint(a, p); int(got) != test[2] {
			t.Fatal(test, got)
		}
	}
	a.Floor = 777
	if mapHint(a, p) != 1018 {
		t.Fatal("special floor")
	}
}
