package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleRandomTurn(t *testing.T) {
	q, l := skillAttackFixture(t, 66, "P1:100 O1:4 A1:6 N1:4 N3:25 TU:3")
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|6|a0|A|FF|" || l.State.ForcePoint != 43 || q.AtPosition(10).Fields[45] != 25 || q.AtPosition(0).Fields[43] != 3 {
		t.Fatal(string(q.Transcript), l.State.ForcePoint, q.AtPosition(0).Fields[43], q.AtPosition(10).Fields[45])
	}
}
func TestBattleRandomNoTarget(t *testing.T) {
	q, l := skillAttackFixture(t, 66, "P1:100 O1:3 A1:8 TU:2")
	if !q.randomSkill(0) || l.State.ForcePoint != 43 || len(q.Output) != 0 || q.AtPosition(0).Fields[43] != 0 {
		t.Fatal(l.State.ForcePoint, string(q.Output), q.AtPosition(0).Fields[43])
	}
}
func TestBattleRandomRevive(t *testing.T) {
	for n, want := range map[uint32]int32{1: 100, 0xffffffff: 150} {
		q, _ := skillAttackFixture(t, 66, "P1:100 O1:4 A1:11")
		d := &q.AtPosition(10).Actor
		d.Enemy.HP, d.Flags = 0, 1
		calls := 0
		q.selection = func() uint32 { calls++; return n }
		if !q.randomSkill(0) || d.Enemy.HP != want || d.Flags != 0 || calls != 1 {
			t.Fatal(string(q.Output), calls, d.Enemy.HP)
		}
	}
}
func TestBattleRandomRecall(t *testing.T) {
	q, l := skillAttackFixture(t, 66, "P1:100 O1:0 A1:8")
	p := &character.Pet{}
	p.Fields[0], p.Fields[9], p.Fields[70] = 3, 30, 18
	l.Pets, l.State.DefaultPet = map[int]*character.Pet{0: p}, 0
	if _, code := q.Insert(0, 0, BattleActor{Number: 3, Owner: 1, Pet: p}); code != 0 {
		t.Fatal(code)
	}
	if !q.randomSkill(0) || l.State.DefaultPet != -1 || p.Fields[70] != 17 || q.Entry(3) != nil || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|8|a0|5|FF|" {
		t.Fatal(l.State.DefaultPet, p.Fields[70], string(q.Output))
	}
}
func TestBattleRandomSacrifice(t *testing.T) {
	q, l := skillAttackFixture(t, 66, "P1:100 O1:0 A1:12")
	enemy := q.AtPosition(10)
	enemy.Fields[66] = 2
	if !q.randomSkill(0) || enemy.Actor.Enemy.HP != 400 || enemy.Fields[66] != 0 || l.State.HP != 0 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|C|a0|0|A|f100001|d64|FF|" {
		t.Fatal(l.State.HP, enemy.Actor.Enemy.HP, string(q.Output))
	}
}
func TestBattleSacrificeCarry(t *testing.T) {
	q, _ := targetFixture(t, 1)
	first, second := &q.AtPosition(10).Actor, &q.AtPosition(11).Actor
	first.Enemy.HP = 10
	second.Enemy.HP = 80
	var hits sacrificeHits
	if !hits.hit(q, 0, 10, 40) || !hits.hit(q, 0, 11, 40) || second.overkill != 30 || second.Enemy.HP != 40 {
		t.Fatal(second.overkill, second.Enemy.HP)
	}
}

func TestBattleRandomDeath(t *testing.T) {
	q, _ := skillAttackFixture(t, 66, "P1:100 O1:4 A1:9")
	calls := 0
	q.selection = func() uint32 {
		calls++
		if calls == 1 {
			return 0
		}
		return 1
	}
	d := &q.AtPosition(10).Actor
	d.enemyExp = 87
	if !q.randomSkill(0) || d.Enemy.HP != 0 || d.State != 6 || calls != 2 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|9|a0|A|f80020|FF|" {
		t.Fatal(calls, d.State, string(q.Output))
	}
	if d.enemyDeaths != 1 || q.ExperienceTotal != 87 || q.Entry(1).Actor.Player.State.KillPetCount != 1 {
		t.Fatal(d.enemyDeaths, q.ExperienceTotal)
	}
}

func TestBattleRandomFullHeal(t *testing.T) {
	q, l := skillAttackFixture(t, 66, "P1:100 O1:0 A1:13")
	ally := &character.Login{State: character.State{WhichType: 1, HP: 50}}
	ally.Status.Values[0] = 100
	if _, code := q.Insert(0, 1, BattleActor{Number: 3, Player: ally}); code != 0 {
		t.Fatal(code)
	}
	if !q.randomSkill(0) || l.State.HP != 0 || ally.State.HP != 100 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|D|a0|0|1|f1|d32|FF|" {
		t.Fatal(l.State.HP, ally.State.HP, string(q.Output))
	}
}
