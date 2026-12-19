package game

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleSelfAttack(t *testing.T) {
	q, l := skillAttackFixture(t, 2506, "AR:50 DD:0")
	l.Status.Values[3] = 60
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if l.State.ForcePoint != 43 || l.State.HP != 55 || q.AtPosition(10).Actor.Enemy.HP != 392 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f1|6C|d0|1|2D|FF|" {
		t.Fatal(string(q.Transcript), l.State.HP, l.State.ForcePoint)
	}
}
func TestBattleSelfCoverHistory(t *testing.T) {
	for _, first := range []int{1, 10} {
		q, l := skillAttackFixture(t, 2506, "AR:50 DD:0")
		l.Status.Values[3] = 60
		ally := *l
		if _, code := q.Insert(0, 1, BattleActor{Number: 11, Player: &ally}); code != 0 {
			t.Fatal(code)
		}
		q.AtPosition(1).Actor.Commands[0] = resource.Command{Action: 40, Target: 0, Tech: -1}
		s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 1, secondary: 1}
		if !s.selfHit(0, first) {
			t.Fatal("self")
		}
		if first == 1 {
			if string(q.Output) != "d0|1|2D|" || l.State.HP != 55 || ally.State.HP != 100 || q.HitCounts[1] != 0 {
				t.Fatal(first, string(q.Output), l.State.HP, ally.State.HP)
			}
		} else if string(q.Output) != "d0|201|2D|1|" || l.State.HP != 100 || ally.State.HP != 55 || q.HitCounts[1] != 1 {
			t.Fatal(first, string(q.Output), l.State.HP, ally.State.HP)
		}
	}
}
