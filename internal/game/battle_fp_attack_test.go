package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleForceCut(t *testing.T) {
	for _, tc := range []struct {
		field          int
		source, target int32
		result         string
	}{
		{0, 43, 60, "100001|14"},
		{59, 43, 60, "4001|14"},
		{60, 23, 80, "2001|14"},
		{61, 43, 60, "8001|14"},
		{-1, 43, 80, "10000001|0"},
		{-2, 43, 80, "20000001|14"},
	} {
		q, l := skillAttackFixture(t, 23, "FR:25 DD:0")
		e := q.AtPosition(10)
		e.Actor.Enemy.FP, e.Actor.Enemy.MaxFP = 80, 100
		e.Fields[66] = 3
		switch tc.field {
		case -1:
			e.Actor.TypeState = 2
		case -2:
			q.barriers[1] = battleBarrier{101, 1}
			q.data.Skills.Techs[1].Text[2] = "AR:1"
		case 0:
		default:
			e.Fields[tc.field] = 2
			e.Fields[7] = 2
		}
		if !q.physicalSkill(0, ReadBattleRules(nil)) || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f"+tc.result+"|FF|" || l.State.ForcePoint != tc.source || e.Actor.Enemy.FP != tc.target || e.Actor.Enemy.HP != 500 || l.State.HP != 100 {
			t.Fatal(tc, string(q.Output), l.State.ForcePoint, e.Actor.Enemy)
		}
		if tc.field == 61 && (e.Fields[7] != 1 || e.Fields[61] != 2) || tc.field == 60 && (q.HitCounts[0] != 1 || e.Fields[60] != 0) || tc.field == 59 && e.Fields[59] != 0 {
			t.Fatal(tc, e.Fields, q.HitCounts)
		}
	}
}
func TestForceCutReduction(t *testing.T) {
	q, l := skillAttackFixture(t, 23, "FR:25")
	other := *l
	other.State.ForcePoint = 83
	other.Items = []*character.Item{{Enabled: true, Fields: [79]int32{45: 13, 46: 4, 63: 1}}}
	q.Entry(2).Actor.Player = &other
	s := strikeContext{battleTargets: q, secondary: 1.5}
	if n, ok := s.fpAmount(0, 10); !ok || n != 15 {
		t.Fatal(n, ok)
	}
}
