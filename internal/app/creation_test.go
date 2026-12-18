package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func checkCreation(t *testing.T, s *server) {
	t.Helper()
	c := character.Creation{Name: "旅人", Fields: [12]int32{1, 100002, 15, 15, 5, 5, 3, 2, 4, 0, 0, 6}}
	roll := func(lo, hi int) int { return lo }
	b, err := s.prepareCreation("alice", c, 123, roll)
	if err != nil {
		t.Fatal(err)
	}
	record, err := b.Main.ListColumns().Record(func(id int32) (string, bool) { return "游民", id == 1 }, nil)
	if err != nil || record != `旅人|1\z15\z1\z15\z5\z5\z3\z2\z0\z0\z0\z0\z0\z旅人\z0\z游民\z0\z100002\z-1|` {
		t.Fatal(record, err)
	}
	a, err := b.Main.Decode()
	if err != nil || a.Name != c.Name || a.DataPlaceNumber != 1 || a.CDKey != "alice" || a.HP != 1<<31-1 || a.Vital != 1500 || a.AllocPoint != 15<<24+5<<18+5<<12+3<<6+2 || a.LastSaveTime != 123 || a.MainJob != 1 || a.GuildID != -1 || a.DefaultPet != -1 || len(b.Items) != 1 || len(b.Skills)+len(b.Contacts)+len(b.Pets) != 0 {
		t.Fatal("initial state", err)
	}
	for i, v := range b.Main {
		if !v.Valid || (i >= 267 && i <= 322 || i >= 343 && i <= 422) && v.Text != "-1" {
			t.Fatal(i, v)
		}
	}
	for i, v := range map[int]string{0: "9200", 1: "27527", 32: "1", 33: "4", 34: "40", 35: "60", 63: "1", 67: "123", 90: "0", 91: "alice", 92: "0", 93: "7"} {
		if b.Items[0][i].Text != v {
			t.Fatal(i, b.Items[0][i])
		}
	}
	if !chooseLoginPoint(&a, s.cfg.data.Travel.Points, roll) || a.Floor == 0 {
		t.Fatal("spawn")
	}
	for _, k := range []int{1, 3, 4, 8, 10} {
		bad := c
		bad.Fields[k] = -1
		if out, e := s.prepareCreation("alice", bad, 123, roll); e == nil || len(out.Items) > 0 || out.Main[263].Valid {
			t.Fatal(k)
		}
	}
}
func TestCreation(t *testing.T) {
	d := &resource.Data{}
	s := server{cfg: settings{data: d}}
	c := character.Creation{Name: "Alice", Fields: [12]int32{0, 100002, 1, 15, 15, 0, 0, 0, 10}}
	roll := func(lo, hi int) int { return hi }
	if _, err := s.prepareCreation("alice", c, 123, roll); err == nil {
		t.Fatal("missing crystal")
	}
	d.Items = &resource.Items{Index: map[int32]int{9200: 0}, Templates: []resource.Template{{Fields: [79]int32{9200}}}}
	d.Travel.Points = resource.LoginPoints{-1: {{0, 1000, 1, 2}}}
	checkCreation(t, &s)
	if b, err := s.prepareCreation("alice", c, 123, func(int, int) int { return 101 }); err == nil || b.Main[0].Valid {
		t.Fatal("failed crystal")
	}
	c.Fields[8], c.Fields[10] = 5, 5
	if c.Validate() == nil {
		t.Fatal("opposing elements")
	}
}
