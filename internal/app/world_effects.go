package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
	"strings"
	"time"
)

func (v inventoryView) itemStats(i *character.Item) (string, int) {
	fields := [...]int{18, 19, 20, 21, 22, 39, 40, 41, 42, 43, 44, 23, 24, 25, 26, 27, 28, 31, 74, 55, 78}
	groups := [...]int{1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 8, 8, 8, 8, 8, 8, 0, 8, 8, 5}
	group, count := 0, 0
	var b strings.Builder
	for j, key := range fields {
		n := i.Fields[key]
		if n == 0 {
			continue
		}
		if groups[j] != group {
			group = groups[j]
			if b.Len() > 508 {
				break
			}
			fmt.Fprintf(&b, "$%d", group)
		}
		label := 474 + j
		if key == 78 {
			label = 497
		}
		s := v.cfg.messages[int32(label)]
		if i.Fields[17] != 0 {
			s += fmt.Sprintf("x%.1f", float64(n)*.01+1)
		} else {
			s += fmt.Sprintf("%+4d", n)
		}
		if count%3 == 2 {
			s += fmt.Sprintf("\n$%d", group)
		} else {
			s += " "
		}
		s = shortField(s, 127)
		if b.Len()+len(s) > 510 {
			break
		}
		b.WriteString(s)
		count++
	}
	return b.String(), count
}
func (v inventoryView) suitNote(i *character.Item, player bool) string {
	if player {
		for j := range v.cfg.data.Crafting.Suits {
			set := &v.cfg.data.Crafting.Suits[j]
			need := min(7, int(set.Fields[5]))
			if need <= 0 || set.Count < 1 || set.Count > 128 || !slices.Contains(set.IDs[:set.Count], i.Fields[0]) {
				continue
			}
			count := 0
			for _, equipped := range v.login.Items[:min(8, len(v.login.Items))] {
				if equipped == nil || !equipped.Enabled {
					continue
				}
				for _, id := range set.IDs[:set.Count] {
					if id == equipped.Fields[0] {
						count++
					}
				}
			}
			label := int32(545)
			if count < need {
				label++
			}
			return shortField(fmt.Sprintf(v.cfg.messages[label], set.Text[0], min(need, count), need, shortField(set.Text[2], 31)), 127)
		}
	}
	return "\n\n"
}
func (v inventoryView) effects(i *character.Item, player bool) string {
	f, m, d := &i.Fields, v.cfg.messages, v.cfg.data
	out, count := v.itemStats(i)
	add := func(s string) { out += shortField(s, 511-len(out)) }
	add(fmt.Sprintf("$4%s %d\n", m[494], f[11]))
	if f[13] != 0 {
		add(fmt.Sprintf("$4%s %04d/%04d ", m[495], f[65], f[13]))
	}
	labels := [...]int32{890, 892, 894, 895, 896, 897, 898, 899, 900, 901, 902, 903, 904, 905, 906, 907, 908, 909, 910, 911, 912, 913, 914, 915, 916, 917, 918, 919, 920, 921, 922, 923, 924, 925, 926, 927, 928, 929, 930, 931, 932, 933, 934, 935, 936, 937, 938, 939, 940, 941, 942, 943, 945, 946, 947, 950, 948, 949, 951, 952, 944, 957}
	kind := f[3]
	label := int32(918)
	if kind >= 0 && int(kind) < len(labels) {
		label = labels[kind]
		if kind <= 1 && f[5] != 0 {
			label++
		}
	}
	if format, ok := m[889]; ok {
		add(shortField(fmt.Sprintf(format, m[label]), 127))
	}
	if kind == 47 {
		add("\n\n\n\n$4" + i.Text[0] + "\n$1" + i.Text[2] + "\n")
	}
	if f[77] != -1 && d.Enemies != nil {
		for j := len(d.Enemies.Bases) - 1; j >= 0; j-- {
			base := &d.Enemies.Bases[j]
			if base.Fields[0] != f[77] {
				continue
			}
			if base.Name != "" {
				s := shortField("$5"+base.Name+m[496], 127)
				add(s)
				if len(s) >= 33 {
					count++
				}
			}
			break
		}
	}
	statLines := (count+3)/3 + 1
	lines, budget := 0, 7
	if desc := d.Messages[f[57]]; desc != "" {
		for j, line := range strings.Split(desc, "\\n") {
			if j == 3 {
				break
			}
			lines++
			if len(line) >= 33 {
				lines++
			}
			if len(line) > 64 {
				lines++
			}
		}
		add(shortField(desc, 256))
		add("\n")
		budget = 11 - max(lines, 4)
	}
	pad := max(0, 3-statLines)
	if statLines < 6 && lines < 3 {
		pad += 6 - max(statLines, 3) - lines
	}
	if i.Text[5] == "ITEM_initSacrifice" || i.Text[5] == "IiSc" {
		add(shortField(fmt.Sprintf(m[549], f[70]), 31))
	}
	if f[68] == 1 {
		t := time.Unix(int64(f[69]), 0)
		add(shortField(fmt.Sprintf(m[962], int(t.Month()), t.Day(), t.Hour(), t.Minute()), 127))
	}
	add(strings.Repeat("\n", max(0, pad)))
	add(v.suitNote(i, player))
	add("$4")
	notes := 0
	for _, on := range []bool{f[53] != 0, f[54] != 0, f[52] != 0, f[4]&8 != 0, f[4]&32 != 0, f[4]&16 != 0} {
		if on {
			notes++
		}
	}
	if notes > 0 {
		budget -= notes + 1
	}
	footer := shortField(d.Messages[f[58]], max(1, budget)*30+1)
	add(footer)
	add("\n")
	if len(footer) < 63 {
		add("\n")
	}
	ordinary := kind < 23 || kind == 55
	for j, on := range []bool{f[52] != 0, f[53] != 0, f[54] == 0, f[4]&8 != 0 && (ordinary || kind >= 56 && kind <= 61), f[4]&32 != 0 && ordinary, f[4]&16 != 0 && ordinary} {
		if on {
			add(m[[6]int32{953, 954, 955, 958, 959, 960}[j]])
		}
	}
	return strings.TrimSuffix(out, " ")
}
