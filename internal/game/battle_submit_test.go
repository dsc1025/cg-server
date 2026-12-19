package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func submitFixture(t *testing.T) (*BattleRuntime, *BattleActor, *resource.Data) {
	t.Helper()
	b, d, l := orderFixture(t, func(lo, hi int) int { return lo })
	a := &b.Entry(1).Actor
	a.State = 2
	a.Commands[0] = a.Commands[1]
	l.State.DefaultPet = -1
	l.State.ItemLimit = 48
	l.Items = make([]*character.Item, 48)
	return b, a, d
}

func TestBattleSimpleInput(t *testing.T) {
	for _, tc := range []struct {
		text                 string
		action, target, tech int32
		bad                  bool
	}{
		{"G", 1, -1, -1, false}, {"N", 0, -1, -1, false}, {"P", 2, -1, -1, false}, {"E", 6, -1, -1, false},
		{"H|A", 4, 10, -1, false}, {"H|0xA", 4, 10, -1, false}, {"H|14", 0, -1, -1, false}, {"H|B", 0, 11, -1, false},
		{"Q|8", 3, 8, -1, false}, {"Q|ff", 3, 255, -1, false}, {"Q|30", 0, -1, -1, false},
		{"M|4", 7, 4, -1, false}, {"M|5", 0, 5, -1, false}, {"M|FF", 7, 255, -1, false},
		{"R|1A", 3000, 26, -1, false}, {"R|FFFFFFFF", 0, -1, -1, false},
		{"I|8|2A", 9, 42, 8, false}, {"I|8|14", 0, -1, -1, true}, {"I|30|1", 0, -1, -1, true}, {"I|7|1", 0, 1, -1, false},
	} {
		b, a, d := submitFixture(t)
		a.Player.Items[28] = &character.Item{Fields: [79]int32{3: 23, 7: 1, 8: 512}}
		result := b.Submit(1, BattleInput{Command: tc.text, Maximum: 48, Page: 1}, d)
		if !result.Notify || result.Violation != tc.bad || a.Commands[0] != (resource.Command{Action: tc.action, Target: tc.target, Tech: tc.tech}) || a.State != 2 || b.ReadyMask() != 1024 {
			t.Fatal(tc, a.Commands, result, b.ReadyMask())
		}
		b.Submit(1, BattleInput{Command: "P"}, d)
		if a.State != 3 || b.ReadyMask() != 1025 || (tc.action == 2) != (a.Commands[1].Action == 0) {
			t.Fatal(tc, a.Commands)
		}
		before := a.Commands
		b.Submit(1, BattleInput{Command: "E"}, d)
		if a.Commands != before {
			t.Fatal("overwrote committed action", tc)
		}
	}
}

func TestBattleOwnedSkills(t *testing.T) {
	b, a, d := submitFixture(t)
	l := a.Player
	l.State.DefaultPet = 0
	pet := &character.Pet{Fields: [73]int32{0: 3, 9: 20, 10: 30}, Skills: [10]int32{100}}
	l.Pets = map[int]*character.Pet{0: pet}
	if _, code := b.Insert(0, 0, BattleActor{Number: 3, Owner: 1, Pet: pet}); code != 0 {
		t.Fatal(code)
	}
	other := &b.Entry(3).Actor
	d.Skills.Skills = []resource.Skill{{Fields: [18]int32{9, 2: 1, 3: 5, 7: 128}}}
	d.Skills.JobIndex = map[int32]int{0: 0}
	d.Skills.SkillIndex = map[int32]int{9: 0}
	d.Skills.Techs[0].Fields = [12]int32{100, 2: 9, 3: 2, 5: 64, 8: 10}
	d.Skills.Techs[0].Text[1] = "TECH_Attack_Magic"
	l.State.Level, l.Status.LevelLimit = 10, 10
	l.Skills = []character.Skill{{ID: 9, Techs: []int32{100}}}
	if r := b.Submit(3, BattleInput{Command: "W|0|A"}, d); r.Notify || other.Commands[0].Action != -1 {
		t.Fatal("pet not an owner")
	}
	if r := b.Submit(1, BattleInput{Command: "S|0|0|A"}, d); r.Violation || a.Commands[0] != (resource.Command{Action: 46, Target: 10, Tech: 100}) || a.State != 3 {
		t.Fatal(a.Commands, r)
	}
	if r := b.Submit(1, BattleInput{Command: "E"}, d); !r.Violation || a.Commands[1].Action != -1 {
		t.Fatal("duplicate")
	}
	if r := b.Submit(1, BattleInput{Command: "W|0|A"}, d); !r.Notify || other.Commands[0] != a.Commands[0] || other.CommandCount != 1 || b.ReadyMask() != 1057 {
		t.Fatal(other.Commands, r, b.ReadyMask())
	}
	before := other.Commands
	b.Submit(1, BattleInput{Command: "W|0|FF"}, d)
	if before != other.Commands || other.CommandCount != 1 {
		t.Fatal("duplicate pet")
	}
}

func TestBattleInputEffects(t *testing.T) {
	b, a, d := submitFixture(t)
	a.Player.Status.Suits = []int32{7}
	d.Crafting.Suits[0].Fields = [36]int32{7, 1, 1, 7300, 100}
	d.Crafting.Suits[0].Text[1] = "100"
	d.Skills.Techs[0].Text[1] = "TECH_CrossCounter"
	b.Submit(1, BattleInput{Command: "H|A"}, d)
	if a.Commands[0].Action != 42 || a.SelectedSuit[0] != 0 || a.OriginalTech[0] != 7300 {
		t.Fatal(a.Commands, a.SelectedSuit)
	}
	b.Entry(1).Fields[48] = 1
	b.Submit(1, BattleInput{Command: "E"}, d)
	if a.Commands[1].Action != 2504 {
		t.Fatal(a.Commands)
	}
	b, a, d = submitFixture(t)
	a.Player.State.OtherFlags = 128
	if r := b.Submit(1, BattleInput{Command: "E"}, d); r.Notify || a.State != 3 || a.Commands[0].Action != 0 || a.Commands[1].Action != 0 {
		t.Fatal(r, a.Commands)
	}
}
