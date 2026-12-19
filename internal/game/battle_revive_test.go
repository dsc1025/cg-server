package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleReviveSoul(t *testing.T) {
	q, l := skillAttackFixture(t, 50, "MD:2 AR:50000 AF:3")
	friend := &character.Login{State: character.State{WhichType: 1, Name: "ally", Penalty: 2, DataFlags1: 5}}
	friend.Status.Values[0] = 90
	if _, code := q.Insert(0, 1, BattleActor{Player: friend, Number: 3, ActionFlags: 0x4000}); code != 0 {
		t.Fatal(code)
	}
	q.AtPosition(0).Actor.Commands[0].Target = 1
	q.notices.Messages = resource.Messages{739: "%s soul|"}
	revived := 0
	q.notices.Revived = func(name string) {
		if name != "ally" {
			t.Fatal(name)
		}
		revived++
	}
	if !q.reviveSkill(0) || friend.State.HP != 48 || friend.State.Penalty != 1 || friend.State.DataFlags1 != 4 || q.AtPosition(1).Actor.ActionFlags != 0 || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|1|f80000|30|FF|" || string(q.Deferred) != "CHT|14|4|3|0|ally soul|" {
		t.Fatal(friend.State.HP, friend.State.Penalty, friend.State.DataFlags1, l.State.ForcePoint, string(q.Output), string(q.Deferred))
	}
	q.Output, q.Deferred = nil, nil
	if !q.reviveSkill(0) || revived != 1 || friend.State.Penalty != 1 || len(q.Deferred) != 0 || l.State.ForcePoint != 36 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|1|f0|0|FF|" {
		t.Fatal(revived, l.State.ForcePoint, string(q.Output))
	}
}

func TestBattleReviveTurn(t *testing.T) {
	q, l := skillAttackFixture(t, 50, "MD:3 AR:500 AF:5")
	enemy := q.AtPosition(10)
	enemy.Actor.Enemy.HP, enemy.Actor.Flags, enemy.Actor.Values[6] = 0, 1, 100
	enemy.Fields[57] = 20
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if enemy.Actor.Enemy.HP != 500 || enemy.Actor.Flags != 0 || l.State.ForcePoint != 43 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|A|f80000|25D|FF|" {
		t.Fatal(enemy.Actor.Enemy, l.State.ForcePoint, string(q.Transcript))
	}
}

func TestBattleRevivePetCredit(t *testing.T) {
	q, l := skillAttackFixture(t, 50, "")
	p := &character.Pet{Flags: 1}
	p.Fields[0], p.Status.Values[0], p.Status.Values[6] = 3, 80, 100
	if _, code := q.Insert(0, 0, BattleActor{Pet: p, Number: 3, Owner: 1}); code != 0 {
		t.Fatal(code)
	}
	a := &q.AtPosition(0).Actor
	a.Commands[0].Target = 5
	q.MagicFlags, q.MagicDuration = 16, 1
	if !q.reviveSkill(0) || p.Flags != 1 || l.State.ForcePoint != 50 || p.Fields[51] != 0 {
		t.Fatal(p.Flags, l.State.ForcePoint, p.Fields[51])
	}
	q.MagicFlags = 0
	if !q.reviveSkill(0) || p.Flags != 0 || p.Fields[9] != 80 || l.State.HelpPoint != 1 || l.State.ResurrectPetCount != 1 || p.Fields[51] != 100 {
		t.Fatal(p.Flags, l.State.HelpPoint, p.Fields)
	}
	a.Commands[0].Action = 45
	for i := 0; i < 2; i++ {
		if !q.healSkill(0) {
			t.Fatal(i)
		}
	}
	if l.State.HealPetCount != 2 || p.Fields[51] != 110 {
		t.Fatal(l.State.HealPetCount, p.Fields[51])
	}
}
