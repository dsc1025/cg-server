package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func skillAttackFixture(t *testing.T, action int32, options string) (battleTargets, *character.Login) {
	t.Helper()
	q, _ := targetFixture(t)
	q.roll = physicalRoll
	q.data.Skills.SkillIndex = map[int32]int{9: 0}
	q.data.Skills.Skills = []resource.Skill{{Fields: [18]int32{9}}}
	tech := &q.data.Skills.Techs[0]
	tech.Skill = 0
	tech.Fields[3], tech.Fields[8] = 5, 7
	tech.Text[2] = options
	a := &q.AtPosition(0).Actor
	a.Commands[0] = resource.Command{Action: action, Target: 10, Tech: 100}
	l := a.Player
	l.Status.Values[2], l.State.Level, l.Status.LevelLimit = 90, 50, 50
	enemy := &q.AtPosition(10).Actor
	enemy.Values[3] = 60
	enemy.Enemy.HP, enemy.Enemy.MaxHP = 500, 500
	enemy.Commands[0].Action = 0
	return q, l
}

func TestBattleStrikeCombinedRates(t *testing.T) {
	q, l := skillAttackFixture(t, 17, "DD:0")
	a, d := &q.AtPosition(0).Actor, &q.AtPosition(10).Actor
	l.State.Tribe, d.EffectiveTribe = 0, 6
	l.Status.Elements, d.Elements = [4]int32{100}, [4]int32{0, 100}
	s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 1, secondary: 1}
	for _, want := range []int32{162, 136} {
		r, ok := s.strike(0, 10, 4, -1, false)
		if !ok || r.damage != want {
			t.Fatal(r, ok, want)
		}
		a.TypeState, d.TypeState, a.Treatment, d.Treatment = 1, 1, 1, 1
		q.data.Progression.Battle = [][20]int32{{2: 125, 6: 67, 18: 100}}
	}
}

func TestBattleSkillMultiHitPayment(t *testing.T) {
	q, l := skillAttackFixture(t, 16, "MD:0 AN:3 AM:3 DD:-50")
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	enemy := &q.AtPosition(10).Actor
	if l.State.ForcePoint != 43 || enemy.Enemy.HP != 338 || enemy.damageCount != 3 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f1|36|a0|dA|f1|36|a0|dA|f1|36|FF|" {
		t.Fatal(string(q.Transcript), l.State.ForcePoint, enemy.Enemy.HP)
	}
}

func TestBattleSkillInsufficientFP(t *testing.T) {
	q, l := skillAttackFixture(t, 17, "DD:50")
	l.State.ForcePoint = 6
	if !q.physicalSkill(0, ReadBattleRules(nil)) || len(q.Output) != 0 || l.State.ForcePoint != 6 || q.AtPosition(10).Actor.damageCount != 0 {
		t.Fatal(string(q.Output), l.State.ForcePoint)
	}
}

func TestBattleCollateralRow(t *testing.T) {
	q, l := skillAttackFixture(t, 4002, "AR:50 DD:0")
	for _, slot := range []int{1, 2, 3} {
		ally := *l
		if slot == 2 {
			ally.State.Position = 1
		}
		ally.Status.Values[3] = 60
		if actual, code := q.Insert(0, slot, BattleActor{Number: slot + 10, Player: &ally}); code != 0 || actual != slot {
			t.Fatal(code)
		}
	}
	q.AtPosition(3).Fields[61] = 1
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if l.State.ForcePoint != 43 || q.AtPosition(10).Actor.Enemy.HP != 392 || q.AtPosition(3).Actor.Player.State.HP != 100 || q.AtPosition(1).Actor.Player.State.HP != 55 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|w0|a0|dA|f1|6C|d3|8001|2D|d1|8001|2D|FF|" {
		t.Fatal(string(q.Transcript), l.State.ForcePoint, q.AtPosition(1).Actor.Player.State.HP)
	}
}

func TestBattleRandomShotRepeat(t *testing.T) {
	q, l := skillAttackFixture(t, 24, "AN:4 AM:4")
	l.Items = []*character.Item{nil, nil, {Enabled: true, Fields: [79]int32{3: 4, 14: 1, 15: 1, 65: 90}}}
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if q.AtPosition(10).Actor.damageCount != 4 || q.AtPosition(10).Actor.Enemy.HP != 372 || l.State.ForcePoint != 43 {
		t.Fatal(string(q.Transcript), q.AtPosition(10).Actor.Enemy.HP, l.State.ForcePoint)
	}
}
