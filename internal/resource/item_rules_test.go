package resource

import (
	"strings"
	"testing"
)

func TestItemRules(t *testing.T) {
	g := geneRates("50\t8\ninvalid\n100\t1")
	if g.Wait(1, 0) != 8 || g.Wait(49, 100) != 60 || g.Wait(1, 1) != 1 {
		t.Fatal(g)
	}
	raw := "19\t11" + strings.Repeat("\t0", 13) + "\t33\t2" + strings.Repeat("\t0", 13) + "\t3\t5"
	rss := parseRSS(raw + "\n" + strings.Replace(raw, "11", "99", 1))
	for _, d := range []int{1, 2, 3, 5} {
		v, ok := rss.Resistance(16, 0, func(lo, hi int) int {
			if lo != 1 || hi != 5 {
				t.Fatal(lo, hi)
			}
			return d
		})
		if !ok || d <= 2 && v != 11 || d > 2 && v != 33 {
			t.Fatal(d, v)
		}
	}
	for _, r := range []int32{0, 17, 1000000} {
		if v, ok := rss.Resistance(r, 0, nil); !ok || v != 0 {
			t.Fatal(r)
		}
	}
	c := &Crafting{Limits: [][2]int32{{7, 1}}}
	timer := ItemTimer{State: 2}
	timer.Start(c, 7, 100)
	timer.Start(c, 7, 200)
	if timer.Expired(160) || !timer.Expired(161) {
		t.Fatal(timer)
	}
	timer.State = 2
	timer.Start(c, 9, 10)
	if timer.Deadline != -50 {
		t.Fatal(timer)
	}
}

func TestAutoLookup(t *testing.T) {
	tail := strings.Repeat("\t0", 14)
	d := Data{files: map[string][]byte{"itemfile": []byte(strings.Repeat("\t", 11) + "2"), "itemautofile": []byte("A\t1" + tail + "\nB\t2" + tail + "\nC\t2" + tail)}}
	if err := d.loadItems(); err != nil {
		t.Fatal(err)
	}
	if d.Items.Auto[1].Name != "A" || d.Items.Auto[2].Name != "C" {
		t.Fatal(d.Items.Auto)
	}
}
