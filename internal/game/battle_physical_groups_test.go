package game

import "testing"

func TestBattlePhysicalGroups(t *testing.T) {
	for _, action := range []int32{28, 33} {
		q, l := skillAttackFixture(t, action, "AN:2 DD:-50")
		q.Entry(1).Actor.Commands[0].Target = 41
		header := "SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|"
		want := header + "dA|1|6C|" + header + "dA|1|6C|FF|"
		hp := int32(284)
		if action == 33 {
			want = header + "dA|1|6C|" + header + "dA|1|36|FF|"
			hp = 338
		}
		if !q.physicalSkill(0, ReadBattleRules(nil)) || string(q.Output) != want || l.State.ForcePoint != 43 || q.HitCounts[10] != 2 || q.Entry(2).Actor.Enemy.HP != hp {
			t.Fatal(action, string(q.Output), l.State.ForcePoint, q.HitCounts)
		}
	}
}
