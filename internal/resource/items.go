package resource

import (
	"errors"
	"strings"
)

type Template struct {
	Fields, Ranges [79]int32
	Text           [13]string
}
type AutoItem struct {
	Name   string
	Fields [15]int32
}
type Items struct {
	Templates []Template
	Index     map[int32]int
	Limit     int32
	Auto      map[int32]AutoItem
	Buckets   [8][30][]int32
}

var descriptors = [76]struct{ slot, kind int }{{0, 1},
	{1, 1},
	{3, 1},
	{5, 1},
	{6, 1},
	{7, 1},
	{8, 1},
	{9, 1},
	{10, 1},
	{11, 1},
	{12, 1},
	{0, 0},
	{1, 0},
	{2, 0},
	{3, 0},
	{4, 0},
	{5, 0},
	{6, 0},
	{7, 0},
	{8, 0},
	{9, 2},
	{10, 0},
	{11, 0},
	{12, 0},
	{13, 2},
	{14, 0},
	{15, 0},
	{16, 0},
	{17, 0},
	{18, 2},
	{19, 2},
	{20, 2},
	{21, 2},
	{22, 2},
	{23, 2},
	{24, 2},
	{25, 2},
	{26, 2},
	{27, 2},
	{28, 2},
	{29, 2},
	{30, 2},
	{31, 2},
	{32, 0},
	{33, 0},
	{34, 0},
	{35, 0},
	{36, 2},
	{37, 2},
	{38, 2},
	{39, 2},
	{40, 2},
	{41, 2},
	{42, 2},
	{43, 2},
	{44, 2},
	{45, 0},
	{46, 0},
	{47, 0},
	{48, 0},
	{49, 0},
	{50, 0},
	{51, 0},
	{52, 3},
	{53, 3},
	{54, 3},
	{55, 2},
	{56, 3},
	{57, 0},
	{58, 0},
	{59, 0},
	{60, 0},
	{61, 0},
	{74, 2},
	{66, 0},
	{78, 2}}
var defaults = [79]int32{0, 0, 0, 26, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0,
	-1, -1, -1, -1, 0, 0, 1, 0, 1, -1, -1, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, -1}

func (a AutoItem) Generate(level int32, roll Random) ([79]int32, bool) {
	f := defaults
	if level < 1 || roll == nil {
		return f, false
	}
	for i, slot := range [...]int{18, 19, 20, 21, 13} {
		base := a.Fields[6+i]
		whole := base / 10
		growth, scale := float64(base-whole)/100, float64(a.Fields[1+i])/100
		value := float64(float32(float64(float32((float64(whole)+growth)*scale)) + growth*scale*float64(level-1)))
		low, high := value*0.9, value*1.1
		if low < -2147483648 || low > 2147483647 || high < -2147483648 || high > 2147483647 {
			return f, false
		}
		lo, hi := int(low), int(high)
		if float64(hi) < high {
			hi++
		}
		if lo > hi {
			lo, hi = hi, lo
		}
		n := roll(lo, hi)
		if n < lo || n > hi {
			return f, false
		}
		f[slot] = int32(n)
	}
	f[0], f[1], f[3], f[5], f[6], f[7], f[70] = 99, a.Fields[13], a.Fields[12], a.Fields[14], 1, 6, level
	if f[5] == 1 {
		f[7] = 10
	}
	return f, true
}

func parseTemplate(f []string) (Template, bool) {
	it := Template{Fields: defaults}
	it.Text[6] = "ITEM_DeleteTimeWatched"
	pos := 0
	for i, d := range descriptors {
		v := ""
		if pos < len(f) {
			v = f[pos]
		} else if i != 75 {
			return Template{}, false
		}
		pos++
		k := d.slot
		switch d.kind {
		case 0:
			if k != 4 {
				it.Fields[k] = decimal(v)
			} else {
				it.Fields[k] = 0
			}
		case 1:
			if v != "" {
				it.Text[k] = clip(v, 31)
			}
		case 2:
			a := decimal(v[:min(len(v), 63)])
			b := a
			if pos < len(f) {
				w := f[pos]
				b = decimal(w[:min(len(w), 63)])
			}
			pos++
			it.Fields[k] = min(a, b)
			diff := b - a
			if diff < 0 {
				diff = -diff
			}
			it.Ranges[k] = diff
		default:
			it.Fields[k] = 0
			if v == "1" || strings.EqualFold(v, "ON") || strings.EqualFold(v, "TRUE") {
				it.Fields[k] = 1
			}
		}
	}
	if it.Text[1] == "" {
		it.Text[1] = it.Text[0]
	}
	a, b := it.Fields[14], it.Fields[15]
	if a == 0 {
		a = b
	}
	it.Fields[14], it.Fields[15] = min(a, b), max(a, b)
	return it, true
}
func (it *Template) Category(extended bool) int {
	if it.Fields[61] == 0 {
		return -1
	}
	if it.Fields[60] == 1 {
		return 6
	}
	n := it.Fields[3]
	if n >= 0 && n <= 21 || n >= 62 && extended {
		return 0
	}
	switch n {
	case 22:
		return 4
	case 25, 26, 28, 29, 30, 31, 36, 37, 44, 45, 46:
		return 5
	case 38, 39:
		return 1
	case 40, 41:
		return 3
	case 43:
		return 2
	}
	return -1
}
func (it *Template) Roll(random func(int, int) int) ([79]int32, bool) {
	v := it.Fields
	for i, n := range it.Ranges {
		if n == 0 {
			continue
		}
		if random == nil {
			return [79]int32{}, false
		}
		v[i] += int32(random(min(0, int(n)), max(0, int(n))))
	}
	return v, true
}
func (c *Items) Choose(category, rank int, random func(int, int) int) (int32, bool) {
	if category < 0 || category >= 8 || rank < 1 {
		return -1, false
	}
	b := c.Buckets[category][:min(30, rank)]
	n := 0
	for _, ids := range b {
		n += len(ids)
	}
	if n == 0 {
		return -1, true
	}
	pos := 0
	if n > 1 {
		if random == nil {
			return -1, false
		}
		pos = random(0, n-1)
		if pos < 0 || pos >= n {
			return -1, false
		}
	}
	for _, ids := range b {
		if pos < len(ids) {
			return ids[pos], true
		}
		pos -= len(ids)
	}
	return -1, false
}
func (d *Data) loadItems() error {
	c := &Items{Index: map[int32]int{}, Auto: map[int32]AutoItem{}}
	var count, highest int32
	rows(d.Raw("itemfile"), func(f []string) {
		if len(f) < 12 {
			return
		}
		id := decimal(f[11])
		highest = max(highest, id)
		count++
		if _, ok := c.Index[id]; ok || id < 0 {
			return
		}
		it, valid := parseTemplate(f)
		if !valid {
			return
		}
		c.Index[id] = len(c.Templates)
		c.Templates = append(c.Templates, it)
	})
	if highest < 1 || highest == 1<<31-1 {
		return errors.New("invalid item id limit")
	}
	if highest+1 <= max(0xa00000, count*3) {
		c.Limit = highest + 1
	}
	bad := false
	rows(d.Raw("itemautofile"), func(f []string) {
		if len(f) < 16 {
			return
		}
		a := AutoItem{Name: clip(f[0], 31)}
		columns(f[1:], a.Fields[:])
		if a.Fields[0] < 0 {
			bad = true
			return
		}
		c.Auto[a.Fields[0]] = a
	})
	if bad {
		return errors.New("invalid auto item")
	}
	for i := range c.Templates {
		it := &c.Templates[i]
		g, l := it.Category(false), it.Fields[11]
		it.Fields[70] = -1
		if g < 0 || l < 1 || l > 30 {
			continue
		}
		it.Fields[70] = 0
		c.Buckets[g][l-1] = append(c.Buckets[g][l-1], it.Fields[0])
	}
	d.Items = c
	return nil
}
