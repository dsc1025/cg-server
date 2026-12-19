package game

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

func guardianFixture(t *testing.T, duel bool) (*World, *BattleRuntime, *resource.Data, *int) {
	t.Helper()
	d := worldData()
	d.Guild = resource.GuildMonsters{Base: map[int32][14]int32{1: {4: 100, 9: 70, 10: 90}}, RankCount: 2, Ranks: [][15]int32{{}, {1, 60, 100}}}
	d.Skills = &resource.Skills{}
	d.Enemies = &resource.Enemies{Last: map[int32]int{100: 0, 305600: 0}, Enemies: []resource.Enemy{{Fields: [46]int32{6: 7, 7: 99, 42: 1}}}, Bases: []resource.EnemyBase{{Name: "默认", Fields: [45]int32{1: 100, 2: 2, 14: 100, 29: 10000}}}, AI: map[int32]resource.AI{7: {{Condition: 0, Action: 7400, Target: 0, Parameter: 99}}}}
	w, err := NewWorld(d, Capacity{Connections: 4, Pets: 1, Items: 3, Objects: 4, NPCs: 2, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	w.GuildGuardians = map[int32]*[3]GuildGuardian{7: {{Active: true, DisplaySlot: 1, Type: 2, Name: "风|兽", Fields: [35]int32{0: 1, 1: 1, 7: 80}}}}
	h, _ := w.AcquireBattle(100, func(lo, hi int) int { return lo })
	calls := 0
	w.BindBattleResources(h, character.PetFactory{Data: d, Config: config.Primary{"petdropbpmax": "0"}, Identity: character.NewGenerator(4)}, func() uint32 { calls++; return 1 })
	b, _ := w.Battle(h)
	b.SkillFlags, b.Initiator, b.Type, b.Round = 20, 0, 1, 0
	if duel {
		b.Type = 2
	} else {
		b.SideKind[1] = 1
	}
	for i := 0; i < 3; i++ {
		l := &character.Login{State: character.State{WhichType: 1, HP: 100, GuildID: 7, MonsterCloseness: [3]int32{1: 100}}, Status: character.Status{Values: [7]int32{100, 4: 90}}}
		side := 0
		if i == 2 {
			side = 1
			if !duel {
				b.Insert(1, 0, BattleActor{Number: 100, Enemy: BattleView{Kind: 2, Level: 5, HP: 100, MaxHP: 100}})
				break
			}
			l.State.GuildID = -1
		}
		if _, code := b.Insert(side, 0, BattleActor{Number: i, Player: l}); code != 0 {
			t.Fatal(i, code)
		}
	}
	if !b.Initialize(BattleNotices{}) {
		t.Fatal("initialize")
	}
	return w, b, d, &calls
}

func guardianRound(b *BattleRuntime, d *resource.Data, round int32) error {
	b.Round = round
	for side := range 2 {
		for i := 0; i < 5; i++ {
			a := &b.Roster[side][i].Actor
			if a.Number < 0 {
				continue
			}
			a.State = 3
			a.Commands[0] = resource.Command{Action: 1, Target: -1, Tech: -1}
		}
	}
	return b.ExecuteTurn(200+round, d, ReadBattleRules(nil))
}

func TestGuardianRounds(t *testing.T) {
	w, b, d, calls := guardianFixture(t, false)
	for round := int32(0); round <= 3; round++ {
		*calls = 0
		if err := guardianRound(b, d, round); err != nil {
			t.Fatal(round, err)
		}
		text := string(b.Transcript)
		if round == 2 {
			if *calls != 51 || !strings.Contains(text, "GMN|m32|1|p0|se5A|bg46|风\\z兽|2710|30|") || !strings.Contains(text, "|1000009|bg|32|GMN|m32|0|") {
				t.Fatal(round, *calls, text)
			}
			for i := range 2 {
				if b.guardians.entries[0][i].chances[0] != -1 {
					t.Fatal("shared charge")
				}
			}
		} else if *calls != 40 || strings.Contains(text, "GMN|") {
			t.Fatal(round, *calls, text)
		}
		if b.AtPosition(50) != nil || b.AtPosition(51) != nil || len(w.npcs.entries) != len(w.npcs.free) || b.AtPosition(0).Actor.Number != 0 || b.AtPosition(10).Actor.Number != 100 {
			t.Fatal("leak", round)
		}
	}
}

func TestGuardianChargeItem(t *testing.T) {
	for _, name := range []string{"ITEM_guildmon", "IuGM"} {
		q, l := durabilityFixture(t)
		a := &q.AtPosition(0).Actor
		a.Commands[0] = resource.Command{Action: 9, Tech: 8, Target: 0}
		l.State.WhichType = 1
		item := &character.Item{Fields: [79]int32{9: 2, 63: 1}, Text: [13]string{7: name}}
		l.Items[8] = item
		q.guardians = &battleGuardians{}
		chances := &q.guardians.entries[0][0].chances
		*chances = [4]int32{-1, 0, -1, 0}
		use := func() bool { return q.battleItemAction(0, ReadBattleRules(nil)) }
		a.State = 1
		if !use() || item.Fields[9] != 2 || len(q.Output) != 0 {
			t.Fatal("inactive")
		}
		a.State = 3
		consume := q.notices.EquipmentChange
		q.notices.EquipmentChange = func(int, int, int) bool { return false }
		if use() || chances[1] != 0 || len(q.Output) != 0 {
			t.Fatal("charge without consumption")
		}
		q.notices.EquipmentChange = consume
		if !use() || item.Fields[9] != 1 || chances[1] != 12800 || string(q.Output) != "ITM|e7|r0|" {
			t.Fatal(name, item.Fields[9], chances, string(q.Output))
		}
	}
}

func TestGuardianDualAndFailure(t *testing.T) {
	w, b, d, calls := guardianFixture(t, true)
	if !b.ChargeGuardian(5) || !b.ChargeGuardian(10) {
		t.Fatal("charge")
	}
	if err := guardianRound(b, d, 1); err != nil {
		t.Fatal(err)
	}
	text := string(b.Transcript)
	if *calls != 61 || !strings.Contains(text, "GMN|m32|1|p0|") || !strings.Contains(text, "GMN|m33|2|pA|se0|bg0|默认|2710|32|") || !strings.Contains(text, "bg|33|GMN|m33|0|") || len(w.npcs.free) != 2 {
		t.Fatal(*calls, text)
	}
	if b.guardians.entries[1][0].chances[3] != 0 || b.guardians.entries[0][1].chances[0] != -1 {
		t.Fatal("consumption")
	}
	if !b.ChargeGuardian(10) {
		t.Fatal("recharge")
	}
	b.guardians.factory.Identity = nil
	if err := guardianRound(b, d, 2); err != nil || b.guardians.entries[1][0].chances[3] != 12800 || len(w.npcs.free) != 2 {
		t.Fatal("generation", err)
	}
	b.guardians.factory.Identity = character.NewGenerator(7)
	b.roll = func(lo, hi int) int {
		if hi == 99 && b.AtPosition(51) != nil {
			return 100
		}
		return lo
	}
	if err := guardianRound(b, d, 3); err == nil || b.AtPosition(51) != nil || len(w.npcs.free) != 2 {
		t.Fatal("AI rollback", err)
	}
}

func TestGuardianLevelOne(t *testing.T) {
	_, b, d, calls := guardianFixture(t, false)
	b.AtPosition(10).Actor.Enemy.Level = 1
	if err := guardianRound(b, d, 2); err != nil || *calls != 40 || strings.Contains(string(b.Transcript), "GMN|") {
		t.Fatal(err, *calls, string(b.Transcript))
	}
	if !b.DetachPlayer(0) || b.guardians.entries[0][0].guild != nil || b.guardians.entries[0][0].chances != [4]int32{-1, -1, -1, -1} {
		t.Fatal("leave")
	}
}

func TestGuardianSubsecondAndEarlyEnd(t *testing.T) {
	w, b, d, _ := guardianFixture(t, true)
	now := time.Unix(205, 800000000)
	if _, ok := b.guardians.factory.Identity.Next(now.Add(-time.Millisecond)); !ok {
		t.Fatal("identity")
	}
	if !b.ChargeGuardian(10) {
		t.Fatal("charge")
	}
	p := &b.AtPosition(0).Actor
	p.State = 3
	p.Player.Status.Values[4] = 999
	p.Commands[0] = resource.Command{Action: 1, Tech: -1, Target: -1}
	b.AtPosition(10).Actor.Player.State.DataFlags1 = 1
	if err := b.ExecuteTurnAt(now, d, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if b.guardians.entries[1][0].chances[3] != 0 || len(w.npcs.free) != 1 || b.AtPosition(51) != nil || !strings.Contains(string(b.Transcript), "END|") || strings.Contains(string(b.Transcript), "GMN|") {
		t.Fatal("pending guardian", string(b.Transcript), b.Order)
	}
}
