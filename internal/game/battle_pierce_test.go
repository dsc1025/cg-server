package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattlePierceSegments(t *testing.T) {
	for _, tc := range []struct {
		mode        string
		front, rear int32
		output      string
	}{
		{"both", 392, 446, "dF|80001|6C|dA|1|36|"},
		{"intercept", 392, 500, "dF|80001|6C|"},
		{"rear reflect", 392, 500, "dF|80001|6C|dA|2001|36|"},
		{"front null", 500, 500, "dF|8001|6C|"},
		{"waiting", 392, 500, "dF|1|6C|"},
	} {
		q, l := skillAttackFixture(t, 2501, "DD:0 SR:50")
		rear := q.AtPosition(10)
		if _, code := q.Insert(1, 5, BattleActor{Number: 3, Enemy: rear.Actor.Enemy, Values: rear.Actor.Values}); code != 0 {
			t.Fatal(code)
		}
		front := q.AtPosition(15)
		front.Actor.Commands[0] = resource.Command{Action: 0, Tech: -1, Target: -1}
		q.Entry(1).Actor.Commands[0].Target = 15
		switch tc.mode {
		case "intercept":
			front.Actor.Commands[0] = resource.Command{Action: 40, Tech: -1, Target: 10}
		case "rear reflect":
			rear.Fields[60] = 1
		case "front null":
			front.Fields[61] = 1
		case "waiting":
			rear.Actor.State = 5
		}
		if !q.physicalSkill(0, ReadBattleRules(nil)) || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|"+tc.output+"FF|" || front.Actor.Enemy.HP != tc.front || rear.Actor.Enemy.HP != tc.rear || l.State.HP != 100 || l.State.ForcePoint != 43 {
			t.Fatal(tc, string(q.Output), front.Actor.Enemy.HP, rear.Actor.Enemy.HP, l.State.HP)
		}
	}
}

func TestBattlePhysicalDoll(t *testing.T) {
	for _, pierce := range []bool{false, true} {
		q, l := durabilityFixture(t)
		l.State.HP = 1
		l.Items[8] = &character.Item{Fields: [79]int32{9: 1, 45: 15, 46: 1, 63: 1}}
		q.Entry(1).Actor.Commands[0].Action = 0
		q.Entry(2).Actor.Values[2] = 100
		s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 1, secondary: 1}
		if pierce {
			if _, ok := s.pierceHit(10, 0); !ok || l.Items[8] == nil || l.State.HP != 0 {
				t.Fatal(ok, string(q.Output), l.State.HP)
			}
		} else if _, ok := s.attackOnce(10, 0, 0, false); !ok || l.Items[8] != nil || l.State.HP != 1 || q.Entry(1).Fields[61] != 0 {
			t.Fatal(ok, string(q.Output), l.State.HP)
		}
	}
}
