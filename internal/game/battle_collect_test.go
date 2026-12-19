package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"slices"
	"testing"
)

func orderFixture(t *testing.T, roll resource.Random) (*BattleRuntime, *resource.Data, *character.Login) {
	t.Helper()
	d := worldData()
	d.Skills = &resource.Skills{TechIndex: map[int32]int{100: 0, 101: 1}, Techs: []resource.Tech{
		{Fields: [12]int32{100, 2: 9}, Text: [3]string{2: "AS:10 DR:10 MR:50 TR:30 QR:20 RR:50 AN:3 AM:5"}},
		{Fields: [12]int32{101, 2: 8}, Text: [3]string{2: "AS:1000 AN:50"}},
	}}
	d.Crafting = &resource.Crafting{Suits: []resource.Suit{{Fields: [36]int32{7, 0, 1, 100, 80}, Text: [3]string{1: "AS:5"}}}}
	w, err := NewWorld(d, Capacity{Connections: 2, Pets: 1, Items: 3, Objects: 2, Battles: 1})
	if err != nil {
		t.Fatal(err)
	}
	h, _ := w.AcquireBattle(1, roll)
	b, _ := w.Battle(h)
	b.Initiator, b.Type, b.SideKind[1], b.SkillFlags = 1, 1, 1, 4
	l := &character.Login{State: character.State{WhichType: 1, HP: 100, ForcePoint: 50}, Status: character.Status{Values: [7]int32{100, 50, 100, 80, 200, 60, 20}, Modifiers: [18]int32{2}}}
	b.Insert(0, 0, BattleActor{Number: 1, Player: l})
	b.Insert(1, 0, BattleActor{Number: 2, Enemy: BattleView{Kind: 2, HP: 50, MaxHP: 100, Agility: 80}})
	if !b.Initialize(BattleNotices{}) {
		t.Fatal("initialize")
	}
	for _, n := range []int{1, 2} {
		a := &b.Entry(n).Actor
		a.State = 3
		a.Commands[0] = resource.Command{Action: 1, Tech: -1, Target: -1}
	}
	return b, d, l
}

func TestBattleCollectSpeed(t *testing.T) {
	var calls [][2]int
	b, d, l := orderFixture(t, func(lo, hi int) int { calls = append(calls, [2]int{lo, hi}); return lo })
	rules := ReadBattleRules(config.Primary{"cap241": "200", "cap241rate": "0.5"})
	e := b.Entry(1)
	a := &e.Actor
	e.Fields[56] = 50
	a.Commands[0] = resource.Command{Action: 17, Tech: 100}
	a.Commands[1] = resource.Command{Action: 17, Tech: 101, Target: 10}
	a.PendingStatus, a.PendingRate = 1, 100
	l.Status.Suits = []int32{7}
	before := l.Status.Values
	if !b.PrepareOrder(d, rules, nil) {
		t.Fatal("prepare")
	}
	if len(b.Order) != 3 || b.Order[0].Speed != 1150 || b.Order[1].Speed != 1100 || !b.Order[1].Secondary || b.Order[2].Speed != 1060 {
		t.Fatal(b.Order)
	}
	if a.Values != [7]int32{100, 50, 100, 80, 240, 90, 30} || a.Modifiers != [8]int32{30, 8, 40, 30} || l.Status.Values != before || a.SelectedSuit[0] != 0 || *b.AttackCount(0) != 3 || e.Fields[65] != 1 || a.PendingStatus != 0 {
		t.Fatal(a, e.Fields[65])
	}
	want := [][2]int{{0, 99}, {0, 100}, {0, 100}, {0, 10}}
	for range 7 {
		want = append(want, [2]int{0, 100})
	}
	want = append(want, [2]int{3, 5})
	if !slices.Equal(calls, want) {
		t.Fatal(calls, want)
	}
	if !b.promote(0, 0, a, d, false) || *b.AttackCount(1) != 40 || a.Commands[0].Target != 10 || a.Commands[1].Action != -1 || a.Cost != -1 || string(b.Output) != "M|ACT|0|" {
		t.Fatal("promotion", a, string(b.Output))
	}
	if !b.flush() || string(b.Transcript) != "M|ACT|0|" || len(b.Output) != 0 {
		t.Fatal("flush")
	}
	b.Output = make([]byte, 0x3fff-len(b.Transcript))
	if b.flush() || string(b.Transcript) != "M|ACT|0|" {
		t.Fatal("overflow")
	}
}

func TestBattleCollectModes(t *testing.T) {
	b, d, l := orderFixture(t, func(lo, hi int) int { return hi })
	a := &b.Entry(1).Actor
	a.Commands[1] = resource.Command{Action: 6, Tech: -1}
	b.Type, b.Round = 2, 0
	rules := ReadBattleRules(nil)
	override := int8(100)
	if !b.CollectOrder(d, rules, &override) || b.Mode != 4 || b.Order[0].Speed != 100000 || a.Commands[0].Action != 6 || b.Order[1].Speed != 500 {
		t.Fatal(b.Mode, b.Order)
	}
	b.Round = 1
	b.SideFlags[0] = 1
	if !b.PrepareOrder(d, rules, nil) || b.Mode != 0 || b.Order[1].Speed != -1000 || b.Order[2].Speed != -1000 || a.ActionFlags&128 == 0 || a.Commands[0].Action != 0 {
		t.Fatal("surprise", b.Order)
	}
	b.SideFlags[0] = 0
	a.Commands[1].Action = -1
	l.Status.Values = [7]int32{}
	if !b.CollectOrder(d, rules, nil) || b.Order[0].Speed != math.MinInt32 {
		t.Fatal("zero max", b.Order)
	}
	b.roll = func(lo, hi int) int { return hi + 1 }
	if b.CollectOrder(d, rules, nil) {
		t.Fatal("invalid draw")
	}
}

func TestBattleCombinations(t *testing.T) {
	b, d, l := orderFixture(t, func(lo, hi int) int { return lo })
	other := *l
	if _, code := b.Insert(0, 0, BattleActor{Number: 3, Player: &other}); code != 0 {
		t.Fatal(code)
	}
	for _, id := range []int{1, 3} {
		a := &b.Entry(id).Actor
		a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	}
	if !b.PrepareOrder(d, ReadBattleRules(nil), nil) || b.Order[0].Combination != 2 || b.Order[1].Combination != 2 || b.Entry(1).Actor.Commands[0].Action != 11 || b.Entry(3).Actor.Commands[0].Action != 11 {
		t.Fatal(b.Order)
	}
	p := &character.Pet{Fields: [73]int32{0: 3}}
	b.Insert(0, 0, BattleActor{Number: 4, Owner: 1, Pet: p})
	b.Insert(1, 5, BattleActor{Number: 5, Enemy: BattleView{Kind: 2}})
	if b.Reachable(0, 10, d.Enemies) || !b.Reachable(5, 10, d.Enemies) || !b.Reachable(0, 15, d.Enemies) {
		t.Fatal("rows")
	}
	p.Flags = 1
	if !b.Reachable(0, 10, d.Enemies) {
		t.Fatal("dead blocker")
	}
	p.Flags = 0
	l.Items = []*character.Item{nil, nil, {Enabled: true, Fields: [79]int32{3: 5}}}
	if !b.Reachable(0, 10, d.Enemies) {
		t.Fatal("ranged")
	}
}
