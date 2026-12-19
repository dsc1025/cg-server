package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleProjectile(t *testing.T) {
	for _, tc := range []struct {
		learned  bool
		fp       int32
		options  string
		existing int
		want     string
	}{
		{false, 50, "-", 0, ""}, {true, 6, "-", 0, ""},
		{true, 7, "-", 0, "1|76|0|0"},
		{true, 50, "ST:1 SR:100", 0, "1|76|2|1"},
		{true, 50, "ST:2 SR:100", 67, "1|80|0|0"},
		{true, 50, "ST:2 SR:100", 65, "1|76|1|1"},
	} {
		q, l := skillAttackFixture(t, 9, "")
		q.data.Skills.TechIndex[200200] = 0
		q.data.Skills.Techs[0].Fields[0] = 200200
		l.State.Name, l.State.ForcePoint = "tester", tc.fp
		l.Status.Modifiers[3] = 100
		if tc.learned {
			l.Skills = []character.Skill{{ID: 9, Techs: []int32{200200}}}
		}
		l.Items = make([]*character.Item, 48)
		l.Items[28] = &character.Item{Fields: [79]int32{0: 0xab, 3: 51, 11: 1, 18: 10, 63: 1}, Text: [13]string{3: tc.options, 7: "IuBb"}}
		a := &q.Entry(1).Actor
		a.Commands[0].Tech = 8
		a.Modifiers[0] = 70
		e := q.Entry(2)
		if tc.existing != 0 {
			e.Fields[tc.existing] = 2
		}
		q.notices.InventoryPage = func(int) int { return 1 }
		q.notices.EquipmentChange = func(owner, pet, slot int) bool {
			if slot != 28 || owner != 1 || pet != -1 {
				t.Fatal(owner, pet, slot)
			}
			l.Items[slot] = nil
			return true
		}
		if !q.battleItemAction(0, ReadBattleRules(nil)) {
			t.Fatal(tc, string(q.Output))
		}
		want, fp := "", tc.fp
		if tc.want != "" {
			want = "SKL|s30E08|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|" + tc.want + "|tester|AB|FF|"
			fp -= 7
		}
		if string(q.Output) != want || l.State.ForcePoint != fp || (l.Items[28] == nil) != (want != "") || a.Modifiers[0] != 70 || l.Status.Modifiers[3] != 100 {
			t.Fatal(tc, string(q.Output), l.State.ForcePoint, a.State)
		}
		hp := int32(500)
		if want != "" {
			hp -= 118
		}
		if tc.existing == 67 {
			hp = 372
		}
		if e.Actor.Enemy.HP != hp {
			t.Fatal(tc, e.Actor.Enemy.HP, hp)
		}
		if tc.existing == 67 && e.Fields[67] != 0 || tc.options == "ST:1 SR:100" && (e.Fields[66] != 108 || e.Actor.PendingStatus != 2) {
			t.Fatal(tc, e.Fields, e.Actor.PendingStatus)
		}
	}
}
