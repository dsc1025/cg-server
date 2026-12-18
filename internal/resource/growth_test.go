package resource

import "testing"

func TestGrowth(t *testing.T) {
	d := Data{files: map[string][]byte{"titlenamefile": []byte("1\t甲\n1\t乙"), "titleconfigfile": []byte("{\n fame >= -10\nEQUIPEVENT=3|4\nTITLE=1\n}\nunknown=2,TITLE=4"), "ridepetfile": []byte("10\t90\t110\n10\t1\t2")}}
	g := d.growth()
	if g.Titles[1] != "甲" || len(g.Rules) != 1 || !g.Rules[0].Equipment || !g.Rules[0].Fame || g.Rules[0].Conditions[1].Args[1] != 4 {
		t.Fatal(g)
	}
	if g.Speed(10, 0) != 90 || g.Speed(10, 11) != 110 || g.Speed(10, 5) != 99 || g.Speed(3, 1) != -1 {
		t.Fatal("ride")
	}
}

func TestChineseTitles(t *testing.T) {
	d := Data{files: map[string][]byte{"titlenamefile": []byte("1\t原名\t中文名\n2\t备用\t \n3\t旧名\n1\t重复\t后值")}}
	titles := d.growth().Titles
	if titles[1] != "中文名" || titles[2] != "备用" || titles[3] != "旧名" {
		t.Fatal(titles)
	}
}
