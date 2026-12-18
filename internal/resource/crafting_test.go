package resource

import (
	"strings"
	"testing"
)

func TestCrafting(t *testing.T) {
	d := Data{Items: &Items{Index: map[int32]int{2: 0}}, Skills: &Skills{SkillIndex: map[int32]int{3: 0}}, files: map[string][]byte{
		"itemrecipefile":      []byte("bad\t4\t2\t3\t0\t9\nvalid\t5\t2\t3\t0\t2" + strings.Repeat("\t", 9)),
		"itemmaterialfile":    []byte("mat\t7\t1\t2\t3" + strings.Repeat("\t", 69)),
		"itemmaterialextfile": []byte("2: {1: 7, 3: 99, 4: 7}\n9: {1: 7}"),
		"suitfile":            []byte("4\tx\t0\t0\t0\t\t0\t0\t99,2,x,2" + strings.Repeat("\t", 31)),
	}}
	if e := d.loadCrafting(); e != nil {
		t.Fatal(e)
	}
	d.loadSuits()
	c := d.Crafting
	c.loadLimits("2,30\n4,60")
	if len(c.Recipes) != 1 || c.Recipes[0].Fields[0] != 5 || len(c.Mappings) != 1 || c.Mappings[[2]int32{2, 1}] != 7 || c.Materials[7].Modifiers[0] != [3]int32{1, 2, 3} || c.Minutes(4) != 60 || c.Minutes(1) != -1 || len(c.Suits) != 1 || c.Suits[0].Count != 1 || c.Suits[0].IDs[1] != 2 {
		t.Fatal("invalid associations")
	}
}
