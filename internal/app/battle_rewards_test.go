package app

import (
	"bufio"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func TestBattleRewardPacket(t *testing.T) {
	r := game.BattleReward{Player: game.BattleRewardGrowth{Experience: 62, Levels: 1}, Skills: []int32{0, 63}, SkillLevels: 2}
	r.Pets[2] = game.BattleRewardGrowth{Experience: 2, Processed: true}
	r.Items[1] = game.BattleRewardItem{Slot: 8, Image: 42, Name: "石|,块"}
	want := textPacket("Gn", "-2|1|10,2|0|2,,,|42\\z石\\yz\\yc块||,,1|11,")
	if got := rewardPacket(r); got != want {
		t.Fatal(got, want)
	}
	if rewardFragment("a中文", 5) != "a中" {
		t.Fatal("utf8")
	}
}

func TestBattleRewardWireRounds(t *testing.T) {
	var first, second game.BattleReward
	first.Player.Experience = 62
	first.Pets[0] = game.BattleRewardGrowth{Processed: true, Experience: 1}
	first.Pets[2] = game.BattleRewardGrowth{Processed: true, Experience: 62, Levels: 2}
	first.Pets[3] = game.BattleRewardGrowth{Processed: true, Experience: 63}
	first.Pets[4] = game.BattleRewardGrowth{Processed: true, Experience: 64}
	first.Items[2] = game.BattleRewardItem{Slot: 9, Image: 33, Name: strings.Repeat("矿", 10) + "|"}
	first.Skills = []int32{1, 0, 63}
	first.SkillLevels = 4
	second.Player.Levels = 1
	second.Skills = []int32{0, 0, 0}
	want := "Gn -2|0|10,0|0|1,2|1|10,3|0|11,||33\\\\z矿矿矿矿矿矿矿矿矿矿\\\\yz|,0|1,,1|11, \nGn -2|1|0,,,,|||,,,, \n"
	if got := rewardPacket(first) + rewardPacket(second); got != want {
		t.Fatalf("got %q want %q", got, want)
	}
	for i := range first.Items {
		first.Items[i] = game.BattleRewardItem{Slot: 8 + i, Image: 1, Name: strings.Repeat("玉", 83)}
	}
	item := "1\\\\z" + strings.Repeat("玉", 83) + "|"
	if got := rewardPacket(first); !strings.Contains(got, item+item+"1\\\\z|,0|1,,1|11, ") {
		t.Fatal(got)
	}
}

func TestBattleRewardDisconnectRetry(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 1)
	d := s.cfg.data
	d.Skills = &resource.Skills{}
	d.Crafting = &resource.Crafting{}
	s.itemRoll = func(lo, hi int) int { return lo }
	now := time.Unix(200, 0)
	h, ok := s.reserveBattle(s.links[0], 1, now)
	if !ok {
		t.Fatal("reserve")
	}
	for i := 0; i < 2; i++ {
		p := s.links[i]
		l := &s.observer(p).login
		l.State.Level, l.State.HP, l.State.DefaultPet = 10, 100, -1
		l.Status.Values[0] = 100
		if s.joinBattle(h, p, 0) != 0 {
			t.Fatal("join", i)
		}
	}
	b, _ := s.world.Battle(h)
	b.SkillFlags = 4
	if !s.initializeBattle(h) {
		t.Fatal("initialize")
	}
	b.Phase, b.Round, b.Winner, b.Counters[1], b.ExperienceTotal = 3, 1, 0, 10, 200
	first, second := s.observer(s.links[0]), s.observer(s.links[1])
	first.login.State.Penalty = 6
	d.Progression.UsePlayer = true
	d.Progression.Player = make([]int32, 13)
	d.Progression.Player[11], d.Progression.Player[12] = 100, 1000
	if s.world.SettleBattleRewards(h, d, s.cfg.primary) || second.login.State.Exp != 50 || first.login.State.Exp != 50 {
		t.Fatal(first.login.State.Exp, second.login.State.Exp)
	}
	if !s.detachCombatant(s.links[1].entry.ID, second) {
		t.Fatal("detach")
	}
	first.login.State.Penalty = 0
	for range 2 {
		if !s.world.SettleBattleRewards(h, d, s.cfg.primary) {
			t.Fatal("retry")
		}
	}
	if err := s.pollBattle(h, b, now); err != nil {
		t.Fatal(err)
	}
	for _, v := range []*player{first, second} {
		a := &v.login.State
		if a.Exp != 50 || a.Level != 11 || a.LevelUpPoint != 4 || a.Charm != 2 || v.walk.battle {
			t.Fatal(a.Exp, a.Level, a.LevelUpPoint, a.Charm)
		}
	}
}

func TestBattleRewardPollOnce(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 1)
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.data.Crafting = &resource.Crafting{}
	s.itemRoll = func(lo, hi int) int { return lo }
	now := time.Unix(200, 0)
	p := s.links[0]
	v := s.observer(p)
	l := &v.login
	l.State.HP, l.State.Level, l.State.Exp, l.State.DefaultPet = 100, 50, 0, -1
	l.Status.Values[0] = 100
	h, ok := s.reserveBattle(p, 1, now)
	if !ok || s.joinBattle(h, p, 0) != 0 {
		t.Fatal("join")
	}
	b, _ := s.world.Battle(h)
	b.SkillFlags = 4
	if !s.initializeBattle(h) {
		t.Fatal("init")
	}
	b.Phase, b.Round, b.Winner, b.Counters[1], b.ExperienceTotal = 3, 1, 0, 50, 10
	if !s.world.SettleBattleRewards(h, s.cfg.data, s.cfg.primary) || l.State.Exp != 12 {
		t.Fatal("grant", l.State.Exp)
	}
	if err := s.pollBattle(h, b, now); err != nil {
		t.Fatal(err)
	}
	if _, live := s.world.Battle(h); live || l.State.Exp != 12 || v.walk.battle || s.world.SettleBattleRewards(h, s.cfg.data, s.cfg.primary) {
		t.Fatal("release", l.State.Exp)
	}
	s.sendSelection(p, []byte("end\n"))
	reader := bufio.NewReader(clients[0])
	var out strings.Builder
	for {
		line, err := reader.ReadString('\n')
		if err != nil {
			t.Fatal(err)
		}
		if line == "end\n" {
			break
		}
		out.WriteString(line)
	}
	if strings.Count(out.String(), "Gn ") != 1 || !strings.Contains(out.String(), maskedNumbers("aPc", 0x2000, 12)) {
		t.Fatal(out.String())
	}
}
