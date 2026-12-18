package resource

import "testing"

func TestGuildResources(t *testing.T) {
	d := Data{Items: &Items{Index: map[int32]int{7: 0}}, files: map[string][]byte{"guildmonsterfile": []byte("3\t9\n3\t6"), "guildmonsterrankfile": []byte("9\t6\n11\t4"), "guildmonsterfavoritefile": []byte("5\n3\n7\t2\t8\t-1\n9\t1\t1\t7"), "guildmonstertextfile": []byte("256\t0\t1\tx")}}
	for _, k := range []string{"guildmonsterfile", "guildmonsterrankfile", "guildmonsterfavoritefile"} {
		if e := d.guildTable(k); e != nil {
			t.Fatal(k, e)
		}
	}
	g := d.Guild
	if g.BaseCount != 4 || g.Base[3][1] != 6 || g.RankCount != 12 || g.Ranks[1][0] != 11 || len(g.MissingItems) != 1 || g.MissingItems[0] != 9 || g.Parameters != [2]int32{5, 3} {
		t.Fatal(g)
	}
	if d.guildTable("guildmonsteritemfile") == nil || d.guildTable("guildmonstertextfile") == nil || d.Guild.Texts != nil {
		t.Fatal("partial publication")
	}
}
