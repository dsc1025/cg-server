package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleSacrificeDamage(t *testing.T) {
	for _, tc := range []struct {
		action        int32
		options       string
		hp, remaining int32
	}{
		{78, "SR:50", 0, 100}, {82, "MD:1 D1:25000", 100, 150}, {82, "MD:2 D1:25000", 100, 75}, {82, "D1:20 D2:30", 100, 170},
	} {
		q, l := skillAttackFixture(t, tc.action, tc.options)
		d := &q.Entry(2).Actor
		d.Enemy.HP = 200
		q.Entry(2).Fields[60] = 2
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		wantProtection := int32(1)
		if tc.action == 78 {
			wantProtection = 2
		}
		if l.State.HP != tc.hp || l.State.ForcePoint != 43 || d.Enemy.HP != tc.remaining || q.Entry(2).Fields[60] != wantProtection {
			t.Fatal(tc, l.State.HP, l.State.ForcePoint, d.Enemy.HP, string(q.Transcript))
		}
	}
}

func TestBattleSacrificeHeal(t *testing.T) {
	q, l := skillAttackFixture(t, 79, "SR:20")
	l.State.Charm, l.State.Name = 12, "actor"
	l.Status.Attributes = [5]int32{1, 1, 1, 1, 1}
	q.notices.Messages = resource.Messages{664: "%s hurt|"}
	l.State.HP = 99
	for i, hp := range []int32{10, 80, 0} {
		friend := *l
		friend.State.HP = hp
		if hp == 0 {
			friend.State.DataFlags1 = 1
		}
		if _, code := q.Insert(0, i+1, BattleActor{Player: &friend, Number: 3 + i}); code != 0 {
			t.Fatal(code)
		}
	}
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if l.State.Charm != 7 || l.State.Injury != 64 || l.State.DeadCount != 0 {
		t.Fatal(l.State.Charm, l.State.Injury, l.State.DeadCount)
	}
	if l.State.HP != 0 || l.State.DataFlags1&1 == 0 || l.State.ForcePoint != 43 || q.AtPosition(0).Actor.State != 6 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|1|f1|d31|2|f1|d31|FF|CHT|14|4|3|60|actor hurt|" {
		t.Fatal(l.State.HP, l.State.ForcePoint, string(q.Transcript))
	}
	for i, want := range []int32{59, 100, 0} {
		if hp := q.AtPosition(i + 1).Actor.Player.State.HP; hp != want {
			t.Fatal(i, hp)
		}
	}
}

func TestBattleHealTurn(t *testing.T) {
	for _, tc := range []struct {
		hp, kind, after int32
		report          string
	}{
		{1, 0, 78, "0|f0|d4D|"},
		{100, 0, 100, "0|f0|d4D|"},
		{1, 2, 1, "0|f10000000|d0|"},
	} {
		q, l := skillAttackFixture(t, 45, "AR:40 AF:2")
		e := q.AtPosition(0)
		e.Actor.Commands[0].Target = 0
		e.Actor.TypeState, e.Actor.Treatment = tc.kind, 1
		l.State.HP = tc.hp
		l.Status.Values[6] = 125
		e.Fields[57] = 10
		q.data.Progression.Battle = [][20]int32{{12: 125}}
		if tc.kind == 0 {
			e.Actor.TypeState = 1
		}
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if l.State.HP != tc.after || l.State.ForcePoint != 43 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|"+tc.report+"FF|BST|a0|t1|REB|a0|f0|g0|" {
			t.Fatal(tc, l.State.HP, l.State.ForcePoint, string(q.Transcript))
		}
	}
}

func TestBattleHealDeadAndInsufficient(t *testing.T) {
	q, l := skillAttackFixture(t, 45, "AR:50")
	target := &q.AtPosition(10).Actor
	target.Enemy.HP, target.Flags = 0, 1
	if !q.healSkill(0) || target.Enemy.HP != 0 || target.Flags != 1 || len(q.Output) != 0 || l.State.ForcePoint != 43 {
		t.Fatal(target.Enemy, string(q.Output), l.State.ForcePoint)
	}
	l.State.ForcePoint = 6
	q.AtPosition(0).Actor.Commands[0].Target = 0
	if !q.healSkill(0) || len(q.Output) != 0 || l.State.ForcePoint != 6 {
		t.Fatal(string(q.Output), l.State.ForcePoint)
	}
}

func TestBattlePercentHeal(t *testing.T) {
	q, l := skillAttackFixture(t, 60, "D1:20 D2:25 AF:3")
	l.State.HP = 80
	q.MagicFlags, q.MagicDuration = 16, 2
	if !q.healSkill(0) || l.State.HP != 100 || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|d1C|" {
		t.Fatal(l.State.HP, l.State.ForcePoint, string(q.Output))
	}
}

func TestBattleRecoveryItem(t *testing.T) {
	q, l := durabilityFixture(t)
	cmd := &q.AtPosition(0).Actor.Commands[0]
	cmd.Action, cmd.Tech, cmd.Target = 9, 8, 0
	l.State.HP, l.State.ForcePoint, l.Status.Values[6] = 10, 5, 120
	item := &character.Item{Fields: [79]int32{9: 2, 63: 1}, Text: [13]string{3: "LP20 LF4 FP50", 7: "IuRc"}}
	l.Items[8] = item
	r := ReadBattleRules(nil)
	if !q.battleItemAction(0, r) || l.State.HP != 40 || l.State.ForcePoint != 5 || item.Fields[9] != 1 || string(q.Output) != "ITM|e0|r0|0|0|d1E|FF|" {
		t.Fatal(string(q.Output), l.State.HP, l.State.ForcePoint, item.Fields)
	}
	q.Output = nil
	item.Text[3] = "FP20 FF4"
	cmd.Target = 10
	q.AtPosition(10).Actor.Flags = 1
	if !q.battleItemAction(0, r) || l.Items[8] != item || string(q.Output) != "ITM|e0|r0|1|FF|" {
		t.Fatal(string(q.Output), l.Items)
	}
	q.Output = nil
	cmd.Target = 0
	if !q.battleItemAction(0, r) || l.State.ForcePoint != 31 || l.Items[8] != nil || string(q.Output) != "ITM|e0|r0|1|0|d1A|FF|" {
		t.Fatal(string(q.Output), l.State.ForcePoint, l.Items)
	}
}
