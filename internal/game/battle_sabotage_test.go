package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleSabotageShield(t *testing.T) {
	q, l := durabilityFixture(t)
	a := &q.Entry(1).Actor
	l.Skills = []character.Skill{{ID: 8}}
	q.data.Skills.SkillIndex = map[int32]int{8: 0}
	q.data.Skills.Skills = []resource.Skill{{Fields: [18]int32{8, 2: 1}}}
	l.Items[2], l.Items[3] = testDurableItem("sword", 1, 9), testDurableItem("shield", 7, 15)
	if a.sabotageSlot(1) != 3 || a.sabotageSlot(20) != 2 || q.JoinSkillMask(1, q.data) != 1 {
		t.Fatal("selection or mask")
	}
	for i := range a.Commands {
		a.Commands[i] = resource.Command{Action: 43, Tech: 100}
	}
	l.Items[8] = &character.Item{Fields: [79]int32{9: 1, 45: 17, 63: 1}}
	if msg, ok := q.sabotageBreak(a, 3); !ok || msg != "" || l.Items[8] != nil || l.Items[3].Fields[65] != 15 || a.Commands[1].Action != 43 {
		t.Fatal("charm")
	}
	q.notices.Messages[357] = "%s:%s|"
	if msg, ok := q.sabotageBreak(a, 3); !ok || msg != "CHT|14|4|3|0|actor:shield|" || l.Items[3] != nil || q.JoinSkillMask(1, q.data) != 0 {
		t.Fatal(msg, ok)
	}
	for _, cmd := range a.Commands {
		if cmd.Action != 0 || cmd.Tech != -1 {
			t.Fatal(cmd)
		}
	}
}
func TestBattleSabotageOutput(t *testing.T) {
	for _, kind := range []int32{-1, 1, 55} {
		q, l := skillAttackFixture(t, 75, "SR:100")
		a := &q.Entry(1).Actor
		a.Commands[0].Target = 0
		l.Items = make([]*character.Item, 8)
		l.State.BaseBaseImageNumber = 0x11
		want := "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|d0|"
		if kind < 0 {
			want += "f1|0|"
		} else {
			l.Items[5] = testDurableItem("w", kind, 15)
			l.Items[5].Fields[4] = 0x10
			want += "f2000001|A|"
			if kind == 55 {
				want += "11|0|FFFFFFFF|"
			}
		}
		if !q.sabotage(0, ReadBattleRules(nil)) || string(q.Output) != want+"FF|" || l.State.ForcePoint != 43 || (kind >= 0) != (len(q.Deferred) > 0) {
			t.Fatal(kind, string(q.Output), string(q.Deferred))
		}
	}
}
