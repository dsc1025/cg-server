package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleResourceAttack(t *testing.T) {
	for _, tc := range []struct {
		action, balance, state int32
		wall                   bool
		after                  int32
		result, msg            string
		mask                   int32
	}{
		{76, 15, 0, false, 0, "100001|5A", "B lost 15", 0x8000000},
		{76, 0, 0, false, 0, "100001|0", "", 0},
		{76, 15, 2, false, 15, "10000001|5A", "B unchanged", 0x8000000},
		{76, 15, 0, true, 15, "20000001|5A", "", 0},
		{77, 10001, 0, false, 9001, "100001|3E8", "B drained 1000", 0x2000},
		{77, 81, 0, true, 61, "100001|14", "B drained 20", 0x2000},
		{77, 81, 2, false, 81, "10000001|0", "B unchanged", 0},
	} {
		q, l := skillAttackFixture(t, tc.action, "DD:0 AR:25")
		d := q.AtPosition(10)
		other := *l
		other.State.Name = "B"
		other.State.Gold, other.State.Exp = tc.balance, tc.balance
		other.Status.Values[3] = 60
		d.Actor.Player = &other
		d.Actor.Enemy = BattleView{}
		d.Actor.TypeState = tc.state
		d.Fields[66], d.Fields[60] = 2, 1
		if tc.wall {
			q.barriers[1] = battleBarrier{101, 2}
			q.data.Skills.Techs[1].Text[2] = "AR:1"
		}
		q.notices.Messages = resource.Messages{735: "%s lost %d", 736: "%s drained %d", 737: "%s unchanged"}
		var updated int32
		q.notices.ResourceUpdated = func(owner int, mask, value int32) {
			if owner != 2 || value != tc.after || updated != 0 {
				t.Fatal(tc, owner, mask, value)
			}
			updated = mask
		}
		if !q.physicalSkill(0, ReadBattleRules(nil)) {
			t.Fatal(tc, string(q.Output))
		}
		balance := other.State.Gold
		if tc.action == 77 {
			balance = other.State.Exp
		}
		msg := tc.msg
		if msg != "" {
			msg = "CHT|14|4|3|0|" + msg
		}
		if balance != tc.after || other.State.HP != 100 || l.State.HP != 100 || l.State.ForcePoint != 43 || updated != tc.mask || d.Fields[60] != 1 || string(q.Deferred) != msg || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f"+tc.result+"|FF|" {
			t.Fatal(tc, balance, updated, string(q.Output), string(q.Deferred))
		}
	}
}

func TestBattleResourcePet(t *testing.T) {
	q, l := skillAttackFixture(t, 77, "AR:25")
	pet := &character.Pet{Fields: [73]int32{0: 3, 9: 100, 41: 80}}
	if _, code := q.Insert(0, 0, BattleActor{Number: 3, Owner: 1, Pet: pet}); code != 0 {
		t.Fatal(code)
	}
	l.State.Gold, l.State.Exp = 35, 123
	if applied, ok := q.loseGold(&q.Entry(3).Actor, 50); !ok || !applied || l.State.Gold != 0 {
		t.Fatal(applied, ok, l.State.Gold)
	}
	s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil)}
	q.Entry(2).Actor.Commands[0] = resource.Command{Action: 77, Tech: 100}
	if _, ok := s.experienceHit(10, 5, 6); !ok || pet.Fields[41] != 60 || l.State.Exp != 123 || string(q.Output) != "d5|1|14|" {
		t.Fatal(ok, pet.Fields[41], l.State.Exp, string(q.Output))
	}
}
