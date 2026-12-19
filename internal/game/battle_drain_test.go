package game

import "testing"

func TestBattleDrain(t *testing.T) {
	for _, tc := range []struct {
		field                  int
		before, source, target int32
		result                 string
	}{
		{0, 500, 100, 392, "1|6C|b28"},
		{0, 12, 92, 0, "21|6C|bC"},
		{59, 300, 80, 462, "4001|A2|b28"},
		{60, 500, 0, 500, "202061|A2|b0"},
		{61, 500, 80, 500, "8001|6C|b0"},
		{-1, 500, 80, 500, "10000001|0|b0"},
		{-2, 500, 80, 500, "20000001|6C|b32"},
	} {
		q, l := skillAttackFixture(t, 80, "AR:50 CH:40 DD:0")
		l.State.HP = 80
		l.State.Charm = 10
		e := q.Entry(2)
		e.Actor.Enemy.HP = tc.before
		switch tc.field {
		case -1:
			e.Actor.TypeState = 2
		case -2:
			q.barriers[1] = battleBarrier{101, 1}
			q.data.Skills.Techs[1].Text[2] = "AR:1"
		case 0:
		default:
			e.Fields[tc.field] = 1
			e.Fields[7] = 50
		}
		source, result := tc.source, tc.result
		if !q.physicalSkill(0, ReadBattleRules(nil)) || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f"+result+"|FF|" || l.State.HP != source || e.Actor.Enemy.HP != tc.target || l.State.ForcePoint != 43 {
			t.Fatal(tc, string(q.Output), l.State.HP, e.Actor.Enemy.HP)
		}
		if tc.field == 60 && (l.State.Injury != 1 || l.State.Charm != 5 || l.State.Penalty != 0) {
			t.Fatal(l.State.Injury, l.State.Charm, l.State.Penalty)
		}
	}
}
