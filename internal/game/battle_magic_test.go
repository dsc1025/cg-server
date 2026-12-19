package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func magicFixture(t *testing.T, action int32) (battleTargets, *character.Login) {
	t.Helper()
	q, l := skillAttackFixture(t, action, "AR:50 MND:123 D1:50 D2:50")
	q.data.Skills.Techs[0].Fields[3] = 1
	l.Status.Values[5] = 123
	q.AtPosition(10).Actor.Values[5] = 123
	q.roll = func(lo, hi int) int {
		if lo == 95 && hi == 105 {
			return 100
		}
		if hi == 99999 {
			return 10101
		}
		return physicalRoll(lo, hi)
	}
	return q, l
}

func TestMagicItemTurn(t *testing.T) {
	for _, handler := range []string{"IuMA", "ITEM_useMagicAttack"} {
		q, l := magicFixture(t, 9)
		q.AtPosition(0).Actor.Commands[0].Tech = 8
		q.MagicFlags, q.MagicDuration = 16, 2
		q.notices.InventoryPage = func(int) int { return 1 }
		l.Items = make([]*character.Item, 48)
		l.Items[28] = &character.Item{Fields: [79]int32{9: 2, 63: 1}, Text: [13]string{7: handler}}
		q.notices.EquipmentChange = func(owner, pet, slot int) bool {
			if owner != 1 || pet != -1 || slot != 28 {
				return false
			}
			l.Items[slot].Fields[9]--
			return true
		}
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if l.Items[28].Fields[9] != 1 || l.State.ForcePoint != 50 || q.AtPosition(10).Actor.Enemy.HP != 499 || string(q.Transcript) != "M|SKL|s76C|f0|i49|l1E|pFFFFFFFF|0|a0|A|f1|d1|FF|" {
			t.Fatal(handler, l.Items[28].Fields[9], l.State.ForcePoint, q.AtPosition(10).Actor.Enemy.HP, string(q.Transcript))
		}
	}
}

func TestMagicReflectionDeathCredit(t *testing.T) {
	for _, severe := range []bool{false, true} {
		q, l := magicFixture(t, 46)
		second := *l
		if _, code := q.Insert(0, 1, BattleActor{Number: 3, Player: &second}); code != 0 {
			t.Fatal(code)
		}
		d := &q.Entry(2).Actor
		d.Enemy.HP, d.enemyExp = 10, 101
		if severe {
			d.ActionFlags |= 0x40
		}
		draws := 0
		q.selection = func() uint32 { draws++; return 0xffffffff }
		refs := []magicReflection{{position: 0, amount: 7}, {position: 1, amount: 8}}
		if !q.replayMagic(10, refs, false) {
			t.Fatal(severe, string(q.Output))
		}
		if draws != 2 || d.enemyDeaths != 2 || q.ExperienceTotal != 100 || q.Entry(1).Actor.ExperienceCredit != 50 || q.Entry(3).Actor.ExperienceCredit != 50 || l.State.KillPetCount != 1 || second.State.KillPetCount != 0 {
			t.Fatal(draws, d.enemyDeaths, q.ExperienceTotal, l.State.KillPetCount, second.State.KillPetCount)
		}
		want := "1|f10021|d7|0|f10021|d8|"
		if severe {
			want = "0|f10061|d7|1|f10061|d8|"
		}
		if string(q.Output) != want {
			t.Fatal(string(q.Output))
		}
	}
}

func TestMagicMissileReflection(t *testing.T) {
	q, l := magicFixture(t, 2509)
	q.AtPosition(10).Fields[60] = 1
	// HitCounts resets before the next actor's command.
	if !q.castMagic(0, ReadBattleRules(nil)) || l.State.HP != 66 || l.State.DamageCount != 2 || q.HitCounts[10] != 2 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|A|f2001|d22|FF|" {
		t.Fatal(l.State.HP, l.State.DamageCount, q.HitCounts, string(q.Output))
	}
}

func TestMagicTurn(t *testing.T) {
	for _, tc := range []struct {
		action, hp, enemy int32
		report            string
	}{
		{46, 50, 467, "A|f1|d21|"},
		{47, 66, 467, "A|f1|d21|"},
		// Missile base 2500/76 truncates to 32, then 38 after scaling and 34 after falloff.
		{2509, 50, 466, "A|f1|d22|"},
	} {
		q, l := magicFixture(t, tc.action)
		l.State.HP = 50
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if l.State.HP != tc.hp || l.State.ForcePoint != 43 || q.AtPosition(10).Actor.Enemy.HP != tc.enemy || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|"+tc.report+"FF|" {
			t.Fatal(tc, l.State.HP, l.State.ForcePoint, q.AtPosition(10).Actor.Enemy.HP, string(q.Transcript))
		}
	}
}

func TestMagicReflectionBreakAndCharm(t *testing.T) {
	q, l := magicFixture(t, 46)
	wear, owner := durabilityFixture(t)
	q.notices = wear.notices
	l.Items, l.State.Name = owner.Items, owner.State.Name
	sword := testDurableItem("sword", 1, 1)
	l.Items[2] = sword
	l.Items[8] = &character.Item{Fields: [79]int32{9: 1, 45: 17, 63: 1}, Text: [13]string{1: "charm"}}
	e := q.AtPosition(10)
	for i, report := range []string{"A|f2010001|d21|", "A|f2810001|d21|"} {
		q.Output, q.Deferred = nil, nil
		e.Fields[63] = 1
		if !q.castMagic(0, ReadBattleRules(nil)) || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|"+report+"FF|" || e.Actor.Enemy.HP != 500 || q.HitCounts[10] != int32(2*i+2) {
			t.Fatal(i, string(q.Output), string(q.Deferred), e.Actor.Enemy.HP, q.HitCounts)
		}
		if i == 0 && (l.Items[8] != nil || l.Items[2] != sword || sword.Fields[65] != 1 || string(q.Deferred) != "CHT|14|4|3|0|actor saved sword with charm|") {
			t.Fatal(l.Items, sword.Fields, string(q.Deferred))
		}
	}
	if l.Items[2] != nil || l.State.HP != 34 || string(q.Deferred) != "CHT|14|4|3|0|actor:[sword]broken|CBC|0|0|22|64|24|32|0|FFFFFFFF|" {
		t.Fatal(l.Items, l.State.HP, string(q.Deferred))
	}
}

func TestMagicAbsorptionSkipsWear(t *testing.T) {
	q, l := durabilityFixture(t)
	l.State.HP = 50
	l.Items[0] = testDurableItem("hat", 8, 51)
	q.AtPosition(0).Fields[62] = 1
	q.AtPosition(10).Actor.Commands[0].Action = 46
	var refs []magicReflection
	if !q.magicTarget(10, 0, magicDamage{amount: 30, critical: true}, false, false, &refs) || l.State.HP != 80 || l.Items[0].Fields[65] != 51 || string(q.Output) != "0|f20003|d1E|" || len(q.Deferred) != 0 {
		t.Fatal(l.State.HP, l.Items[0].Fields, string(q.Output), string(q.Deferred))
	}
}

func TestMagicBlockedCost(t *testing.T) {
	for _, action := range []int32{46, 47, 2509} {
		q, l := magicFixture(t, action)
		q.MagicFlags, q.MagicDuration = 16, 2
		q.notices.Messages = resource.Messages{740: "%s blocked|"}
		l.State.Name = "caster"
		want := int32(43)
		if action == 2509 {
			want = 50
		}
		if !q.castMagic(0, ReadBattleRules(nil)) || l.State.ForcePoint != want || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|FF|CHT|14|4|3|0|caster blocked|" || q.HitCounts[10] != 0 {
			t.Fatal(action, string(q.Output), l.State.ForcePoint)
		}
	}
}

func TestMagicCombinedReflections(t *testing.T) {
	q, l := magicFixture(t, 46)
	if _, code := q.Insert(1, 1, BattleActor{Number: 11, Enemy: BattleView{Kind: 2, HP: 100, MaxHP: 100}}); code != 0 {
		t.Fatal(code)
	}
	q.AtPosition(0).Actor.Commands[0].Target = 41
	q.AtPosition(11).Actor.Values[5] = 123
	q.AtPosition(11).Actor.State = 3
	q.AtPosition(11).Actor.Commands[0] = resource.Command{Action: 0, Tech: -1, Target: -1}
	q.AtPosition(10).Fields[63], q.AtPosition(11).Fields[63] = 2, 2
	l.Items = make([]*character.Item, 12)
	hat := testDurableItem("hat", 8, 51)
	l.Items[0] = hat
	q.notices.Messages = resource.Messages{660: "%s:", 661: "[%s]", 741: "half|"}
	l.State.Name = "caster"
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if l.State.HP != 34 || l.State.DamageCount != 1 || hat.Fields[65] != 50 || l.State.ForcePoint != 43 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|A|f10001|d21|B|f4010001|d21|FF|CHT|14|4|3|0|caster:[hat]half|" {
		t.Fatal(l.State.HP, l.State.DamageCount, hat.Fields[65], string(q.Transcript))
	}
}
