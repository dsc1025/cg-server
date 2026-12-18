package config

import (
	"testing"
	"time"
)

func TestResolveRules(t *testing.T) {
	if ResolveRules(nil, nil) != (Rules{SkillSlots: 15}) {
		t.Fatal("wrong defaults")
	}
	for raw, want := range map[int32]int32{-1: 15, 0: 0, 30: 30, 31: 30} {
		primary := map[string]int32{"maxskillnum": raw, "lotterypetfastmode": -1}
		got := ResolveRules(primary, map[string]int32{"Itemdeletetime": 60})
		if got.SkillSlots != want || got.ItemDeleteTime != time.Minute || got.Lottery != (Lottery{PetFast: true}) {
			t.Fatal("wrong rule", got)
		}
	}
}
