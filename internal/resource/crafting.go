package resource

import (
	"errors"
	"gopkg.in/yaml.v3"
	"slices"
	"strings"
)

type Recipe struct {
	Name   string
	Fields [14]int32
}
type Material struct {
	Name      string
	ID        int32
	Modifiers [24][3]int32
}
type Suit struct {
	Text   [3]string
	Fields [36]int32
	IDs    [128]int32
	Count  int
}
type Crafting struct {
	Recipes     []Recipe
	RecipeIndex map[int32]int
	Materials   map[int32]Material
	Mappings    map[[2]int32]int32
	Suits       []Suit
	Limits      [][2]int32
}

func (d *Data) loadCrafting() error {
	c := &Crafting{RecipeIndex: map[int32]int{}, Materials: map[int32]Material{}, Mappings: map[[2]int32]int32{}}
	var r Recipe
	fill(r.Fields[:], -1)
	var high int32
	rows(d.Raw("itemrecipefile"), 256, func(f []string) {
		r.Name = legacyPrefix(f[0], 63)
		for i, v := range f[1:min(len(f), 15)] {
			if v == "" {
				continue
			}
			n := decimal(v)
			r.Fields[i] = n
			switch i {
			case 0:
				high = max(high, n)
			case 2:
				if _, ok := d.Skills.SkillIndex[n]; !ok {
					return
				}
			case 1, 4, 5, 6, 7, 8:
				if _, ok := d.Items.Index[n]; !ok {
					return
				}
			}
		}
		if len(f) < 15 {
			return
		}
		if r.Fields[0] >= 0 {
			c.RecipeIndex[r.Fields[0]] = len(c.Recipes)
		}
		c.Recipes = append(c.Recipes, r)
		fill(r.Fields[:], -1)
	})
	if high < 1 {
		return errors.New("invalid recipe ids")
	}
	high = 0
	var m Material
	rows(d.Raw("itemmaterialfile"), 256, func(f []string) {
		m.Name = legacyPrefix(f[0], 63)
		if len(f) > 1 && f[1] != "" {
			m.ID = decimal(f[1])
			high = max(high, m.ID)
		}
		if len(f) < 2 {
			return
		}
		for i, v := range f[2:min(len(f), 74)] {
			if v != "" {
				m.Modifiers[i/3][i%3] = decimal(v)
			}
		}
		if len(f) >= 74 {
			if m.ID >= 0 {
				c.Materials[m.ID] = m
			}
			m = Material{}
		}
	})
	if high < 1 {
		return errors.New("invalid material ids")
	}
	root, e := ParseYAML("itemmaterialextfile", d.files["itemmaterialextfile"])
	if e != nil {
		return e
	}
	if root != nil && root.Kind == yaml.MappingNode {
		for i := 0; i < len(root.Content); i += 2 {
			id, ok := Integer(root.Content[i])
			types := root.Content[i+1]
			if _, found := d.Items.Index[id]; !ok || !found || types.Kind != yaml.MappingNode {
				continue
			}
			for j := 0; j < len(types.Content); j += 2 {
				kind, a := Integer(types.Content[j])
				mat, b := Integer(types.Content[j+1])
				if _, exists := c.Materials[mat]; !a || !b || kind < 0 || !exists {
					break
				}
				c.Mappings[[2]int32{id, kind}] = mat
			}
		}
	}
	d.Crafting = c
	return nil
}
func (d *Data) loadSuits() {
	var s Suit
	fill(s.Fields[:], -1)
	rows(d.Raw("suitfile"), 4096, func(f []string) {
		for i, v := range f[:min(40, len(f))] {
			v = legacyPrefix(v, 255)
			switch i {
			case 1, 5, 9:
				s.Text[i/4] = legacyPrefix(v, 127)
			case 8:
				for j, raw := range strings.Split(v, ",") {
					if j >= 128 {
						break
					}
					if raw == "" {
						continue
					}
					n := strings.TrimLeft(raw, " \t")
					if len(n) > 0 && (n[0] == '+' || n[0] == '-') {
						n = n[1:]
					}
					if len(n) == 0 || n[0] < '0' || n[0] > '9' {
						break
					}
					id := decimal(raw)
					if _, ok := d.Items.Index[id]; ok {
						s.IDs[j] = id
						s.Count++
					}
				}
			default:
				if i >= 10 {
					s.Fields[i-4] = decimal(v)
				} else if v != "" {
					s.Fields[[8]int{0, -1, 1, 2, 3, -1, 4, 5}[i]] = decimal(v)
				}
			}
		}
		if len(f) >= 40 {
			d.Crafting.Suits = append(d.Crafting.Suits, s)
			s = Suit{}
			fill(s.Fields[:], -1)
		}
	})
}
func (c *Crafting) loadLimits(raw string) {
	lines(raw, 1024, func(line string) {
		if strings.HasPrefix(line, "#") {
			return
		}
		id, v, ok := strings.Cut(line, ",")
		if ok {
			c.Limits = append(c.Limits, [2]int32{decimal(id), decimal(v)})
		}
	})
	slices.SortStableFunc(c.Limits, func(a, b [2]int32) int { return int(a[0] - b[0]) })
}
func (c *Crafting) Minutes(id int32) int32 {
	lo, hi := 0, len(c.Limits)-1
	for lo <= hi {
		mid := (lo + hi) / 2
		r := c.Limits[mid]
		if r[0] == id {
			return r[1]
		}
		if r[0] < id {
			lo = mid + 1
		} else {
			hi = mid - 1
		}
	}
	return -1
}
