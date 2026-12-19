package game

import (
	"strings"
	"testing"
)

func TestBattleInstantDefense(t *testing.T) {
	for _, tc := range []struct {
		effect, draw     int
		tag, charges, fp int32
		flag             string
	}{
		{59, 0, 0, 0, 43, "84000"}, {61, 0, 0, 1, 43, "88000"}, {60, 100, 0, 2, 43, "8"}, {60, 99, 0, 2, 50, "282020"}, {0, 0, 1, 2, 43, "8"}, {0, 0, 0, 2, 43, "80020"},
	} {
		q, l := skillAttackFixture(t, 34, "SR:50")
		e := q.Entry(2)
		e.Actor.creditTag = tc.tag
		e.Fields[7] = 2
		if tc.effect != 0 {
			e.Fields[tc.effect] = 1
		}
		q.roll = func(lo, hi int) int {
			if lo == 0 && hi == 100 {
				return tc.draw
			}
			return hi
		}
		if !q.deathSkill(0) || !strings.HasSuffix(string(q.Output), "dA|f"+tc.flag+"|FF|") || l.State.ForcePoint != tc.fp || e.Fields[7] != tc.charges {
			t.Fatal(tc, string(q.Output), l.State.ForcePoint, e.Fields[7])
		}
		if (tc.flag == "282020") != (l.State.DeadCount == 1) || (tc.flag == "80020") != (e.Actor.State == 6) || e.Actor.Enemy.HP != 500 {
			t.Fatal(tc, l.State.DeadCount, e.Actor.State, e.Actor.Enemy.HP)
		}
	}
}

func TestBattleDeathSkills(t *testing.T) {
	for _, action := range []int32{26, 73} {
		q, l := skillAttackFixture(t, action, "SR:100")
		e := q.Entry(2)
		e.Actor.enemyExp = 99
		notices := 0
		q.notices.ForcedDeath = func(name string, rate int32, success bool) {
			if !success || rate != 100 {
				t.Fatal(rate, success)
			}
			notices++
		}
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if q.ExperienceTotal != 99 || e.Actor.enemyDeaths != 1 || e.Actor.Enemy.HP != 0 || l.State.KillPetCount != 1 {
			t.Fatal(q.ExperienceTotal, e.Actor.enemyDeaths, e.Actor.Enemy.HP, l.State.KillPetCount)
		}
		if action == 26 {
			if notices != 0 || l.State.ForcePoint != 50 || !strings.Contains(string(q.Transcript), "s64|f0|i49|l1E|pFFFFFFFF|0|a0|dA|f80020|A|FF|") {
				t.Fatal(string(q.Transcript), notices)
			}
		} else if notices != 1 || l.State.ForcePoint != 43 || !strings.Contains(string(q.Transcript), "a0|A|f80020|FF|") {
			t.Fatal(string(q.Transcript), notices)
		}
	}
	q, l := skillAttackFixture(t, 73, "SR:100")
	q.MagicDuration, q.MagicFlags = 2, 16
	if !q.deathSkill(0) || l.State.ForcePoint != 50 || q.Entry(2).Actor.Enemy.HP != 500 || !strings.Contains(string(q.Output), "FF|CHT|") {
		t.Fatal(string(q.Output))
	}
}
