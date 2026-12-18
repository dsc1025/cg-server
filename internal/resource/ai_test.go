package resource

import "testing"

func TestConditions(t *testing.T) {
	b := Battle{}
	s := AISelf{HP: 40, MaxHP: 100, FP: 10, MaxFP: 100}
	r := func(int, int) int { return 0 }
	var want [95]int
	for _, k := range []int{0, 1, 2, 3, 7, 10, 19, 25, 26, 27, 28, 29, 37, 56, 58, 61, 89, 90, 91, 94} {
		want[k] = 1
	}
	for k := 72; k <= 81; k++ {
		want[k] = 1
	}
	for k, v := range want {
		if n := b.Condition(k, s, r); n != v {
			t.Errorf("condition %d got %d want %d", k, n, v)
		}
	}
	b.Members[1][0] = Member{Valid: true, Active: true, Position: 11, HP: 1, MaxHP: 10, Status: [6]int32{4: 1}}
	for _, k := range []int{11, 12, 14, 20, 63} {
		if b.Condition(k, s, r) != 1 {
			t.Fatal(k)
		}
	}
}
func TestTargets(t *testing.T) {
	b := Battle{}
	for i := range 2 {
		p := int32(i * 10)
		b.Members[i][0] = Member{Valid: true, Active: true, Position: p, HP: 10, Kind: 3, Extended: true, Image: 100000}
		b.Members[i][1] = Member{Valid: true, Active: true, Position: p + 1, HP: 20, Weapon: 4, Extended: true, Extra: [7]int32{6: 1}, Image: 0x1879a, Status: [6]int32{1, 1, 1, 1, 1, 1}}
	}
	want := [44]int32{4, 11, 1, 11, 1, 10, 0, 11, 1, 11, 1, 11, 1, 11, 1, 11, 1, 11, 1, 11, 1, 1, 0, 10, 0, 10, 0, 10, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 10, 10, 10}
	for k, v := range want {
		if n := b.Target(k, 4, func(a, b int) int { return a }); n != v {
			t.Errorf("target %d got %d want %d", k, n, v)
		}
	}
}
func TestActions(t *testing.T) {
	c := Skills{TechIndex: map[int32]int{3: 0}, Techs: []Tech{{}}, SkillIndex: map[int32]int{}}
	r := func(a, b int) int { return a }
	a := AI{{0, 0, 3, 99}, {0, 0, 7400, 99}}
	b := Battle{}
	for skill, action := range skillAction {
		c.Techs[0].Fields[2] = skill
		cmd := Command{Action: -1}
		if a.Choose(AISelf{}, &b, 10, 0, &c, r, &cmd) != 0 || cmd.Action != action || cmd.Tech != 3 {
			t.Fatal(skill)
		}
	}
	cmd := Command{}
	if a.Choose(AISelf{}, &b, 10, 1, &c, r, &cmd) != 1 || cmd.Action != 1 || cmd.Tech != -1 {
		t.Fatal(cmd)
	}
	cmd.Tech = 3
	for f, v := range map[int32]int32{64: 10, 128: 30, 256: 41, 384: 30, 448: 10} {
		c.Techs[0].Fields[5] = f
		if cmd.BattleTarget(&c) != v {
			t.Fatal(f)
		}
	}
}
