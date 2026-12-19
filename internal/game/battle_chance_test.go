package game

import "testing"

func TestBattleChanceAndMark(t *testing.T) {
	for _, tc := range []struct {
		action, level, fp, mark int32
		report                  string
	}{
		{29, 1, 43, 0, "dA|0|"}, {39, 40, 50, 1, "dA|f80000|"}, {39, 41, 50, 0, "dA|f0|"}, {39, 51, 50, 0, "dA|f0|"},
	} {
		q, l := skillAttackFixture(t, tc.action, "SR:99")
		e := q.AtPosition(10)
		e.Actor.Enemy.Level = tc.level
		if !q.chanceSkill(0) || e.Fields[58] != tc.mark || l.State.ForcePoint != tc.fp || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|"+tc.report+"FF|" {
			t.Fatal(tc, string(q.Output), e.Fields[58], l.State.ForcePoint)
		}
	}
}
