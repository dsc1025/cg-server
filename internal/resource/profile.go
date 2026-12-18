package resource

import "strings"

type Category struct {
	ID, Value int32
	Text      string
	Counts    [3]int32
}
type Categories struct {
	Version int32
	Entries []Category
}

func categories(raw string, version int32) Categories {
	c := Categories{Version: version}
	rows(raw, 256, func(f []string) {
		if len(f) >= 3 && !strings.HasPrefix(f[0], " ") {
			c.Entries = append(c.Entries, Category{ID: decimal(f[0]), Value: decimal(f[1]), Text: f[2]})
		}
	})
	return c
}
func (c Categories) Find(id int32) *Category {
	for i := range c.Entries {
		if c.Entries[i].ID == id {
			return &c.Entries[i]
		}
	}
	return nil
}
func (c Categories) Adjust(id int32, column int, add bool) bool {
	if len(c.Entries) == 0 || column < 0 || column >= 3 {
		return false
	}
	r := c.Find(id)
	if id < 0 || r == nil {
		r = &c.Entries[0]
	}
	if add {
		r.Counts[column]++
	} else if r.Counts[column] > 0 {
		r.Counts[column]--
	}
	return true
}

type MailRules [][3]int32

func mailRules(raw string) MailRules {
	var m MailRules
	r := [3]int32{-1, -1, -1}
	rows(raw, 256, func(f []string) {
		columns(f, r[:])
		if len(f) >= 3 {
			m = append(m, r)
			fill(r[:], -1)
		}
	})
	return m
}
func (m MailRules) Index(id int32) int {
	for i := len(m) - 1; i >= 0 && id >= 0; i-- {
		if m[i][0] == id {
			return i
		}
	}
	return -1
}
func (m MailRules) TotalWeight() uint32 {
	var total uint32
	for _, r := range m {
		total += uint32(r[2])
	}
	return total
}
