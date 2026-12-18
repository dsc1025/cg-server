package resource

import (
	"strings"
	"testing"
)

func TestEnemyGroup(t *testing.T) {
	line := func(s string, n int) string { return s + strings.Repeat("\t", n-1-strings.Count(s, "\t")) + "\n" }
	d := Data{files: map[string][]byte{
		"enemybasefile": []byte(line("A\t1", 46) + line("B\t2", 46)),
		"petstylefile":  []byte("1: 6\n2: 7"),
		"enemyfile":     []byte(line("x\t\t8\t2\t10\t5", 48) + line("y\t\t8\t1", 48) + line("z\t\t9\t5", 48)),
		"groupfile":     []byte(line("g\t\t1\t\t\t8\t9", 35) + line("g\t\t2\t\t\t8\t8", 35)),
		"enemymsgfile":  []byte(line("6\t5", 26) + line("6\t7", 26)),
	}}
	if e := d.loadEnemies(); e != nil {
		t.Fatal(e)
	}
	c := d.Enemies
	if c.Bases[0].Style != 1 || c.Bases[1].Style != 7 || len(c.Enemies) != 2 || c.Enemies[0].Fields[2] != 5 || len(c.Groups) != 1 || c.Groups[0].Enemies[0] != 0 || c.Groups[0].Enemies[1] != -1 || c.Last[8] != 1 || c.TalkIndex[6] != 0 {
		t.Fatal("enemy data")
	}
}
