package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestTimecardSnapshot(t *testing.T) {
	k, limits, b := fixture()
	b.Main[0], b.Main[257] = value(1), value(120)
	b.Items[0][93], b.Items[0][65] = value(8), value(2)
	s := Selected{Lock: Lock{Key: k}, Bundle: b, Limits: limits}
	l, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	timers := character.NewTimers(nil)
	if !timers.Active(&l.State, 100, true) {
		t.Fatal("start")
	}
	l.Items[8].Fields[65]--
	state, saved := l.State, timers
	saved.Logout(&state, 150)
	snap, err := b.LoginSnapshot(k, l, state, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	s.Bundle = snap.Copy()
	got, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	if timers.Fever != 220 || l.State.FeverHaveTime != 120 || got.State.FeverHaveTime != 70 ||
		got.State.DataFlags1&256 == 0 || got.Items[8].Fields[65] != 1 || b.Items[0][65] != value(2) {
		t.Fatal("checkpoint")
	}
	resumed := character.NewTimers(nil)
	if !resumed.Active(&got.State, 1000, true) || resumed.Fever != 1070 || resumed.Active(&got.State, 1070, false) ||
		got.State.FeverHaveTime != 0 || got.State.DataFlags1&256 != 0 {
		t.Fatal("resume or expiry")
	}
}

func TestGrowthSnapshot(t *testing.T) {
	k, limits, b := fixture()
	b.Main[0], b.Main[8] = value(1), value(10)
	b.Pets[0][0], b.Pets[0][8] = value(3), value(1)
	b.Pets[0][11], b.Pets[0][12], b.Pets[0][42] = value(100), value(100), value(2)
	b.Pets[0][52], b.Pets[0][73], b.Pets[0][74] = value(2), value(71), value(72)
	s := Selected{Lock: Lock{Key: k}, Bundle: b, Limits: limits}
	l, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	d := &resource.Data{Skills: new(resource.Skills), Crafting: new(resource.Crafting)}
	d.Skills.SkillIndex = map[int32]int{11: 0}
	d.Skills.Skills = []resource.Skill{{}}
	if !l.DeleteSkill(1) || !l.SetSkill(4, 11, d.Skills, 10) {
		t.Fatal("skill slots")
	}
	pet := l.Pets[1]
	if changed, err := l.AllocatePoint(pet, 1, d, nil); err != nil || !changed {
		t.Fatal(changed, err)
	}
	pet.OrderSkill(0, 1)
	d.Skills.JobIndex = map[int32]int{l.State.MainJob: 0}
	d.Skills.Jobs = []resource.Job{{}}
	d.Skills.Skills[0].Fields[3] = 5
	d.Skills.Experience = map[int32][]int32{0: {0, 10, 20, 30, 40}}
	if gain, ok := l.AddSkillExperience(4, 35, d.Skills); !ok || !gain.LevelChanged {
		t.Fatal("skill experience")
	}
	l.State.Fame = 200999
	l.SetTitleSlot(3, character.Title{ID: 123, Maker: 7})
	l.State.IndexOfEqTitle = 3
	l.State.OwnTitle, l.State.Position = "旅人 A", 1
	snap, err := b.LoginSnapshot(k, l, l.State, [5]int32{})
	if err != nil {
		t.Fatal(err)
	}
	s.Bundle = snap.Copy()
	reloaded, err := s.DecodeLogin()
	if err != nil {
		t.Fatal(err)
	}
	got := reloaded.Pets[1]
	if reloaded.Skills[1].ID != -1 || reloaded.Skills[4].ID != 11 || len(s.Bundle.Skills) != 1 {
		t.Fatal("skill snapshot")
	}
	if reloaded.Skills[4].Level != 2 || reloaded.Skills[4].Experience != 35 || reloaded.State.Fame != 200999 {
		t.Fatal("experience or fame lost")
	}
	if got.Fields[12] != 200 || got.Fields[42] != 1 || got.Skills[0] != 72 || got.Skills[1] != 71 || got.Sequences != pet.Sequences || b.Pets[0][12] != value(100) {
		t.Fatal("pet snapshot")
	}
	if reloaded.State.OwnTitle != "旅人 A" || reloaded.State.Position != 1 ||
		reloaded.State.IndexOfEqTitle != 3 || reloaded.State.Titles[3] != 123 || reloaded.State.TitleMakerIDs[3] != 7 {
		t.Fatal("title snapshot")
	}
}
