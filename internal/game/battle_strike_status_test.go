package game

import "testing"

func TestStrikeInfliction(t *testing.T) {
	for _, action := range []int32{32, 74} {
		q, l := skillAttackFixture(t, action, "SR:100 CH:4 SK:78 DD:0")
		if !q.physicalSkill(0, ReadBattleRules(nil)) || q.Entry(2).Fields[68] != 4 || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f80001|6C|FF|" {
			t.Fatal(action, string(q.Output), q.Entry(2).Fields)
		}
	}
}
func TestStrikeProvoke(t *testing.T) {
	q, _ := skillAttackFixture(t, 4001, "SR:10000 SR2:10000 CH:2 DD2:-25")
	e := q.Entry(2)
	if !q.physicalSkill(0, ReadBattleRules(nil)) || e.Fields[49] != 1 || e.Fields[50] != 2 || e.Fields[51] != 10000 || e.Fields[52] != -25 {
		t.Fatal(e.Fields)
	}
	e.Actor.Commands[0].Target = 1
	if !q.prepareTarget(10, 1, e, &e.Actor) || e.Actor.Commands[0].Target != 0 || e.Fields[50] != 1 || e.modifiedDamage(100) != 75 {
		t.Fatal(e.Fields, e.Actor.Commands)
	}
}
