package resource

import (
	"strings"
	"testing"
)

func TestNPCColumns(t *testing.T) {
	line := "wArP\t" + strings.Repeat("门", 22) + "\t0\t4\t5\t1\t1\t0\t100\t-2\t-3\t-4\t-5\t-6\t0\t0\t0\t1\t0\t0\t0\t0\t1\t0\t中文\textra"
	a := newActive(1)
	dynamic := strings.Replace(line, "\t0\t4", "\t1\t4", 1)
	a.load(line+"\n"+dynamic+"\nunknown"+line+"\nWarp\tshort", true)
	list := a.NPCs(0, DungeonKey{})
	if len(list) != 1 {
		t.Fatal(list)
	}
	n := list[0]
	if n.TypeName() != "Warp" || len(n.Name) != 63 || n.Argument != "中文" || n.Fields[7] != 2 || n.Fields[10] != 5 || n.Fields[11] != -6 {
		t.Fatal(n)
	}
	k := DungeonKey{4, 5}
	if !a.Publish(k, DungeonRows{NPC: []string{dynamic}}) || len(a.NPCs(1, k)) != 1 || !a.Release(k) || len(a.NPCs(1, k)) != 0 {
		t.Fatal("dynamic npc")
	}
}
