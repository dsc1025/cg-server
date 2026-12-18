package resource

import (
	"strings"
	"testing"
)

func TestTemplates(t *testing.T) {
	row := func(id, name, level string) string {
		f := make([]string, 104)
		f[0] = name
		f[11] = id
		i := 0
		for _, d := range descriptors {
			if d.kind == 0 {
				switch d.slot {
				case 11:
					f[i] = level
				case 61:
					f[i] = "1"
				}
			}
			if d.kind == 2 {
				f[i] = "11"
				f[i+1] = "5"
				i++
			}
			i++
		}
		return strings.Join(f, "\t")
	}
	d := Data{files: map[string][]byte{"itemfile": []byte(strings.Join([]string{row("2", "A", "1"), row("2", "B", "2"), row("3", "C", "30"), row("5", "D", "31")}, "\n"))}}
	if e := d.loadItems(); e != nil {
		t.Fatal(e)
	}
	c := d.Items
	it := c.Templates[0]
	if len(c.Templates) != 3 || it.Text[1] != "A" || it.Text[6] != "ITEM_DeleteTimeWatched" || it.Fields[78] != 5 || it.Ranges[78] != 6 || c.Templates[2].Fields[70] != -1 {
		t.Fatal(it)
	}
	last := func(a, b int) int { return b }
	if v, ok := it.Roll(last); !ok || v[78] != 11 {
		t.Fatal(v)
	}
	if v, ok := c.Choose(0, 1, nil); !ok || v != 2 {
		t.Fatal(v)
	}
	if v, ok := c.Choose(0, 31, last); !ok || v != 3 {
		t.Fatal(v)
	}
	if _, ok := c.Choose(0, 0, last); ok {
		t.Fatal("zero rank")
	}
}
