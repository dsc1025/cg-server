package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"testing"
)

func TestBattleRewardShares(t *testing.T) {
	q, l := skillAttackFixture(t, 1, "")
	q.Round, q.ExperienceTotal, q.Counters[1] = 2, 211, 50
	second := &character.Login{State: character.State{WhichType: 1, HP: 1, Level: 50}}
	if _, code := q.Insert(0, 1, BattleActor{Number: 3, Player: second}); code != 0 {
		t.Fatal(code)
	}
	third := &character.Login{State: character.State{WhichType: 1, HP: 1, Level: 50}}
	if _, code := q.Insert(0, 2, BattleActor{Number: 4, Player: third, PassCount: 2, ExperienceCredit: 10}); code != 0 {
		t.Fatal(code)
	}
	calls := 0
	q.notices.SkillFever = func(n int, now int32) bool { calls++; return n == 1 }
	q.notices.RewardParty = func(n int) (int, bool) { return 2, n == 1 }
	cfg := config.Primary{"maxlevel": "50"}
	if !q.prepareRewards(cfg) || !q.prepareRewards(cfg) || calls != 2 || q.ExperienceTotal != 201 || q.rewards.participants != 2 || q.rewards.eligible != 2 || q.rewards.levels != 100 {
		t.Fatal(calls, q.ExperienceTotal, q.rewards)
	}
	for range 2 {
		for slot := 0; slot < 3; slot++ {
			if !q.grantGrowth(slot, cfg) {
				t.Fatal(slot)
			}
		}
	}
	if l.State.Exp != 309 || second.State.Exp != 146 || third.State.Exp != 0 {
		t.Fatal(l.State.Exp, second.State.Exp, third.State.Exp)
	}
}

func TestBattleRewardGrowthRetry(t *testing.T) {
	q, l := skillAttackFixture(t, 1, "")
	q.Round, q.ExperienceTotal, q.Counters[1] = 1, 100, 1
	l.State.Level, l.State.DefaultPet = 1, 0
	p := &character.Pet{Capacity: 2000}
	p.Fields[0], p.Fields[8], p.Fields[9], p.Fields[70], p.Fields[45] = 3, 1, 10, 2, 1<<24
	l.Pets = map[int]*character.Pet{0: p}
	if _, code := q.Insert(0, 0, BattleActor{Number: 3, Pet: p, Owner: 1, CommandCount: 1}); code != 0 {
		t.Fatal(code)
	}
	a := &q.Entry(1).Actor
	a.ActionFlags |= 0x10000
	cfg := config.Primary{"maxlevel": "3"}
	draws, recalc := 0, 0
	q.roll = func(lo, hi int) int { draws++; return 0 }
	q.notices.Recalculate = func(a *BattleActor) bool { recalc++; return recalc > 1 }
	if !q.prepareRewards(cfg) || q.Entry(1).Fields[10] != 0 || q.grantGrowth(0, cfg) || l.State.Exp != 19 || l.State.Level != 3 || draws != 0 {
		t.Fatal(l.State.Exp, l.State.Level, draws)
	}
	crafting := q.data.Crafting
	q.data.Crafting = nil
	if q.grantGrowth(0, cfg) || draws != 10 || p.Fields[41] != 19 {
		t.Fatal(draws, p.Fields)
	}
	q.data.Crafting = crafting
	for range 2 {
		if !q.grantGrowth(0, cfg) || draws != 10 || recalc != 2 || l.State.LevelUpPoint != 8 || l.State.Charm != 3 || l.State.Exp != 19 || p.Fields[41] != 19 || p.Fields[42] != 2 || p.Fields[51] != 1000 || p.Fields[11] != 8 {
			t.Fatal(draws, recalc, l.State.LevelUpPoint, l.State.Charm, p.Fields)
		}
	}
}

func TestBattleRewardLimits(t *testing.T) {
	if rewardEligible(2, 2, 1, 0) || !rewardEligible(30, 50, 1, 0) || rewardEligible(1, 0, 0, 0) || rewardEligible(1, 0, 10, 1) {
		t.Fatal("eligibility")
	}
	if rewardAmount(300, false, false, 15, 10, 2) != 600 || rewardAmount(300, false, false, 16, 10, 2) != 380 || rewardAmount(300, false, false, 1, 31, 2) != 1 || rewardTotal(0x79d77470, 20) != 0x79d7747f {
		t.Fatal("amount")
	}
	cfg := config.Primary{"partyexprate": "99,130"}
	if rates, ok := cfg.PartyExperienceRates(); !ok || rates != [5]int32{99, 130, 130, 130, 130} {
		t.Fatal(rates)
	}
	cfg["partyexprate"] = "100,,120"
	if _, ok := cfg.PartyExperienceRates(); ok {
		t.Fatal("missing rate")
	}
}
