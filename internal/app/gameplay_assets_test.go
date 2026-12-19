package app

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
)

func gameplaySend(t *testing.T, s *server) func(string, ...int32) string {
	t.Helper()
	p := s.links[0]
	return func(op string, args ...int32) string {
		t.Helper()
		result, out := s.route.route(p.entry, p.owner, []byte(Numbers(op, args...)), time.Unix(100, 0))
		if result != handled {
			t.Fatal(op, result)
		}
		return string(out)
	}
}

func TestGameplayInventory(t *testing.T) {
	s := gameplayFixture(t)
	s.cfg.primary = config.Primary{"extbagpage": "1"}
	send := gameplaySend(t, s)
	v := s.observer(s.links[0])
	l := &v.login
	l.State.ItemLimit = 48
	l.Items = append(l.Items, make([]*character.Item, 20)...)
	item := l.Items[8]
	if got := send("yi", 8, 9, -1); got == "" || l.Items[9] != item || l.Items[8] != nil {
		t.Fatal("move", got)
	}
	if got := send("SWITMP", 9, 1, 8); got == "" || l.Items[28] != item || l.Items[9] != nil {
		t.Fatal("page transfer", got)
	}
	if got := send("SWITM", 1); !strings.HasPrefix(got, "rU ") || v.inventoryPage != 1 {
		t.Fatal("page", got)
	}
	if got := send("SWITMM", 8, 9); got != "" || l.Items[28] != item {
		t.Fatal("reserved", got)
	}
	if got := send("SWITMP2", 1, 8, 0, 8); got == "" || l.Items[8] != item || l.Items[28] != nil {
		t.Fatal("return", got)
	}
	send("SWITM", 0)
	l.State.Dir = 2
	if got := send("QpfE", 40, 30, 0, 8); got == "" || l.Items[8] != nil || len(s.world.GroundObjects()) != 1 {
		t.Fatal("drop", got)
	}
	if got := send("fIM", 40, 30, 2); got == "" || l.Items[8] == nil || l.Items[8].Fields[0] != 123 || len(s.world.GroundObjects()) != 0 {
		t.Fatal("pickup", got)
	}
}

func TestGameplaySkillsAndRecipes(t *testing.T) {
	s := gameplayFixture(t)
	send := gameplaySend(t, s)
	d := s.cfg.data
	l := &s.observer(s.links[0]).login
	l.Skills = []character.Skill{{ID: 7, Level: 2, Sequence: 1}, {ID: 8, Level: 1, Sequence: 2}}
	d.Skills.SkillIndex = map[int32]int{7: 0, 8: 1}
	d.Skills.JobIndex = map[int32]int{l.State.MainJob: 0}
	d.Skills.Skills = []resource.Skill{{Name: "forge", Fields: [18]int32{0: 7, 3: 10}}, {Name: "mine", Fields: [18]int32{0: 8, 3: 10}}}
	d.Crafting.Recipes = []resource.Recipe{{Fields: [14]int32{0: 5, 1: 123, 2: 7}}}
	d.Items = &resource.Items{Index: map[int32]int{123: 0}, Templates: []resource.Template{{Text: [13]string{"sword"}, Fields: [79]int32{11: 1}}}}
	l.State.Recipes[0] = 1 << 5
	if got := send("Noeb", 0, 1); !strings.HasPrefix(got, "cNE 1|8|mine|") || !strings.Contains(got, "\ncNE 0|7|forge|") || l.Skills[0].ID != 7 || l.Skills[0].Sequence != 2 || l.Skills[1].Sequence != 1 {
		t.Fatal("order", got)
	}
	if got := send("fS", 1); got != "" {
		t.Fatal("unrelated skill", got)
	}
	if got := send("fS", 0); !strings.HasPrefix(got, "xmgQ 0 5|1|123|sword||19|1|") {
		t.Fatal("recipe", got)
	}
}

func TestGameplayPet(t *testing.T) {
	s := gameplayFixture(t)
	send := gameplaySend(t, s)
	v := s.observer(s.links[0])
	l := &v.login
	s.itemRoll = func(lo, hi int) int { return lo }
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3, 8: 1, 52: 2}, Text: [5]string{"龙"}, Skills: [10]int32{12, 34}}}
		return true
	}) {
		t.Fatal("setup")
	}
	pet := l.Pets[0]
	pet.Fields[32] = 5
	item := l.Items[8]
	item.Fields[3], item.Fields[9], item.Fields[10] = 56, 1, 1
	if got := send("Cpa", 0, 8, 1, 0); got == "" || pet.Equipment[0] != item || l.Items[8] != nil {
		t.Fatal("equip", got)
	}
	if got := send("Cpa", 1, 0, 0, 8); got == "" || pet.Equipment[0] != nil || l.Items[8] != item {
		t.Fatal("unequip", got)
	}
	if got := send("LKQy", 2, 0, 0, 0, 0); got != maskedNumbers("IsSy 0", 0x1000000, 2) || pet.Fields[70] != 2 || l.State.DefaultPet != 0 {
		t.Fatal("battle pet", got)
	}
	status, out := s.route.route(s.links[0].entry, v.lock.Key, []byte("ycX 0 小龙 \n"), time.Unix(100, 0))
	if status != handled || string(out) != textPacket("IsSy 0", protocol.Number(0x800000)+"|小龙|") || pet.Text[1] != "小龙" || pet.Text[2] != "a" {
		t.Fatal("rename", string(out))
	}
	if got := send("HJQp", 0, 0, 1); pet.Skills[0] != 34 || pet.Skills[1] != 12 {
		t.Fatal("order", got)
	}
	if got := send("Ukuy", 0, 1); got == "" || l.Pets[0] != nil || l.Pets[1] != pet {
		t.Fatal("swap", got)
	}
	if got := send("FvWm", 40, 30, 1); got == "" || l.Pets[1] != nil || len(s.world.GroundObjects()) != 1 {
		t.Fatal("drop pet", got)
	}
}

func TestGameplayTargetSelection(t *testing.T) {
	s := gameplayFixture(t)
	send := gameplaySend(t, s)
	p, q := s.links[0], s.links[1]
	v, u := s.observer(p), s.observer(q)
	if got := send("klF", 40, 30, 12); got != v.parameterPacket(46, 12) || v.parameter != 12 {
		t.Fatal("parameter", got)
	}
	v.login.State.Dir = 2
	v.login.Skills = []character.Skill{{ID: 221}}
	u.login.State.DataFlags1 |= 8
	u.login.State.Level, u.login.State.HP, u.login.Status.Values[0] = 11, 9, 20
	if !s.transferPlayers(q, point(frontCell(p, v)), time.Unix(99, 0), false, nil) {
		t.Fatal("target")
	}
	if got := send("iET", 0); got != textPacket("ysVc", "b|0|") || len(v.targets) != 1 || v.targets[0].id != q.entry.ID {
		t.Fatal(got, v.targets)
	}
	if got := send("McVa", 0); got != textPacket("ND", "b|11|0|9|20|0|0|") {
		t.Fatal(got)
	}
	if got := send("as"); got != textPacket("LY", "b|0|") || len(v.targets) != 2 || v.targets[0].id != p.entry.ID {
		t.Fatal(got, v.targets)
	}
	if got := send("mjCv", 1); got != textPacket("nFV", "b|11|0|9|20|0|0|") || len(v.targets) != 1 {
		t.Fatal(got)
	}
	q.entry.Closing = true
	if got := send("McVa", 0); got != textPacket("ND", "") {
		t.Fatal("stale target", got)
	}
}

func TestGameplayGold(t *testing.T) {
	s := gameplayFixture(t)
	send := gameplaySend(t, s)
	v := s.observer(s.links[0])
	a := &v.login.State
	a.Gold, a.Dir = 75, 2
	s.cfg.messages[508] = "got %d"
	if got := send("woz", 40, 30, 50); got != maskedNumbers("aPc", -0x78000000, 25) || a.Gold != 25 || len(s.world.GroundObjects()) != 1 {
		t.Fatal(got, a.Gold)
	}
	if got := send("woz", 40, 30, 50); got != "" || a.Gold != 25 {
		t.Fatal(got, a.Gold)
	}
	if got := send("fIM", 40, 30, 2); got != maskedNumbers("aPc", -0x78000000, 75)+textPacket("Zd", "got 50") || a.Gold != 75 || len(s.world.GroundObjects()) != 0 {
		t.Fatal(got, a.Gold)
	}
	if got := send("fIM", 40, 30, 2); got != "" || a.Gold != 75 {
		t.Fatal(got, a.Gold)
	}
}

func TestGameplayGrowth(t *testing.T) {
	s := gameplayFixture(t)
	send := gameplaySend(t, s)
	v := s.observer(s.links[0])
	l := &v.login
	l.State.LevelUpPoint, l.State.Str = 1, 500
	if got := send("IHw", 0); !strings.HasPrefix(got, "aPc ") || !strings.HasSuffix(got, Numbers("kg", 0)) || l.State.Vital != 100 {
		t.Fatal(got, l.State.Vital)
	}
	if got := send("IHw", 0); got != Numbers("kg", 0) || l.State.Vital != 100 {
		t.Fatal(got)
	}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3, 8: 1, 12: 500, 42: 1}}}
		return true
	}) {
		t.Fatal("pet setup")
	}
	if got := send("kjSK", 0, 2); !strings.HasPrefix(got, "IsSy ") || !strings.HasSuffix(got, Numbers("sA", 0, 0)) || l.Pets[0].Fields[13] != 100 {
		t.Fatal(got, l.Pets[0].Fields)
	}
	if got := send("kjSK", 0, 2); got != Numbers("sA", 0, 0) || l.Pets[0].Fields[13] != 100 {
		t.Fatal(got)
	}
}
