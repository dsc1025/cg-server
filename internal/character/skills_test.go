package character

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestSkillGrowthAndOrder(t *testing.T) {
	d := &resource.Skills{
		SkillIndex: map[int32]int{11: 0}, JobIndex: map[int32]int{1: 0},
		Skills:     []resource.Skill{{Fields: [18]int32{3: 6, 8: 1, 12: 4, 13: 1, 14: -3}}},
		Experience: map[int32][]int32{1: {0, 10, 20, 30, 40, 50}},
	}
	l := Login{State: State{WhichType: 1, MainJob: 1, JobRank: 1, Power: 99, Intelligence: 2, Charm: 100}}
	l.Skills = []Skill{{ID: 11, Level: 4, Sequence: 3}, {ID: -1}, {ID: 12, Sequence: 1}}
	gain, ok := l.AddSkillExperience(0, 60, d)
	if !ok || !gain.LevelChanged || gain.Bonuses != [3]int32{1, 1, 2} || l.Skills[0].Level != 5 || l.State.Charm != 100 {
		t.Fatal(gain, l.Skills)
	}
	if dest, ok := l.OrderSkill(0, -1); !ok || dest != 2 || l.Skills[0].Sequence != 1 || l.Skills[2].Sequence != 3 {
		t.Fatal(dest, l.Skills)
	}
	if _, ok := l.OrderSkill(0, 1); ok || l.Skills[0].Sequence != 1 {
		t.Fatal("empty destination")
	}
}

func TestRecipeLearning(t *testing.T) {
	d := &resource.Skills{
		SkillIndex: map[int32]int{215: 0}, JobIndex: map[int32]int{1: 0},
		Skills: []resource.Skill{{Fields: [18]int32{3: 5}}},
		Techs: []resource.Tech{
			{Fields: [12]int32{0: 1, 2: 215, 3: 1, 10: 31, 11: 2047}},
			{Fields: [12]int32{0: 2, 2: 215, 3: 2, 10: 5, 11: -1}},
		},
	}
	l := Login{State: State{MainJob: 1}, Skills: []Skill{{ID: 215, Level: 2}}}
	l.RefreshTechs(0, d, 10)
	if l.State.Recipes[0] != -2147483648 || l.State.Recipes[63] != -2147483648 || len(l.Skills[0].Techs) != 1 || l.Skills[0].Techs[0] != 2 {
		t.Fatal(l.State.Recipes, l.Skills)
	}
}

func TestTitleRules(t *testing.T) {
	l := Login{State: State{Fame: 5, IndexOfEqTitle: -1}}
	for i := range l.Titles {
		l.SetTitleSlot(i, Title{ID: -1, Maker: -1})
	}
	g := resource.Growth{Titles: map[int32]string{7: "甲"}, Rules: []resource.TitleRule{
		{ID: 7, Fame: true, Conditions: []resource.Condition{{Kind: 3, Operator: 1, Args: []int32{10}}}},
		{ID: 7, Fame: true, Conditions: []resource.Condition{{Kind: 3, Operator: 5, Args: []int32{5}}}},
	}}
	if add, remove, ok := l.UpdateTitles(&g, 2); !ok || add != 1 || remove != 0 || l.State.Titles[0] != 7 || l.Titles[0].Text != "甲" {
		t.Fatal(add, remove, ok)
	}
	l.State.IndexOfEqTitle, l.State.Fame = 0, 4
	if add, remove, ok := l.UpdateTitles(&g, 2); !ok || add != 0 || remove != 1 || l.State.IndexOfEqTitle != -1 || l.State.Titles[0] != -1 {
		t.Fatal(add, remove, ok)
	}
}
