package resource

import (
	"gopkg.in/yaml.v3"
	"strings"
)

type EnemyBase struct {
	Name   string
	Fields [45]int32
	Style  int32
}
type Enemy struct {
	Names  [2]string
	Fields [46]int32
	Base   int
}
type EnemyGroup struct {
	Names   [2]string
	Fields  [33]int32
	Enemies [10]int
}
type Enemies struct {
	AI                                map[int32]AI
	Bases                             []EnemyBase
	Enemies                           []Enemy
	Groups                            []EnemyGroup
	Talks                             [][26]int32
	BaseIndex, First, Last, TalkIndex map[int32]int
}

func label(s string) string {
	for strings.HasPrefix(s, "  ") {
		s = s[1:]
	}
	if len(s) > 63 {
		if i := strings.IndexByte(s, '|'); i >= 0 && len(s)-i <= 63 {
			return clip(s, 63-len(s)+i) + s[i:]
		}
	}
	return clip(s, 63)
}
func (d *Data) loadEnemies() error {
	c := &Enemies{BaseIndex: map[int32]int{}, First: map[int32]int{}, Last: map[int32]int{}, TalkIndex: map[int32]int{}}
	last := map[int32]int{}
	var b EnemyBase
	reset := func() { fill(b.Fields[:], -1); b.Fields[34] = 0; b.Style = 1 }
	reset()
	rows(d.Raw("enemybasefile"), 256, func(f []string) {
		b.Name = clip(label(f[0]), 31)
		for i, v := range f[1:min(len(f), 46)] {
			if v != "" {
				if n := decimal(v); n < 1<<31-1 {
					b.Fields[i] = n
				}
			}
		}
		if len(f) < 46 {
			return
		}
		id := b.Fields[0]
		if _, ok := c.BaseIndex[id]; !ok {
			c.BaseIndex[id] = len(c.Bases)
		}
		last[id] = len(c.Bases)
		c.Bases = append(c.Bases, b)
		reset()
	})
	root, e := ParseYAML("petstylefile", d.files["petstylefile"])
	if e != nil {
		return e
	}
	if root != nil && root.Kind == yaml.MappingNode {
		for i := 0; i < len(root.Content); i += 2 {
			id, a := Integer(root.Content[i])
			style, ok := Integer(root.Content[i+1])
			if a && ok && id >= 0 && style >= 1 && style <= 7 && last[id] > 0 {
				c.Bases[last[id]].Style = style
			}
		}
	}
	rows(d.Raw("enemyfile"), 256, func(f []string) {
		if len(f) < 48 {
			return
		}
		var v Enemy
		v.Names = [2]string{label(f[0]), clip(f[1], 63)}
		columns(f[2:], v.Fields[:])
		idx, ok := c.BaseIndex[v.Fields[1]]
		if !ok {
			return
		}
		v.Base = idx
		a, b := v.Fields[2], v.Fields[3]
		if a == 0 {
			a = b
		}
		v.Fields[2], v.Fields[3] = min(a, b), max(a, b)
		id := v.Fields[0]
		if _, ok := c.First[id]; !ok {
			c.First[id] = len(c.Enemies)
		}
		c.Last[id] = len(c.Enemies)
		c.Enemies = append(c.Enemies, v)
	})
	rows(d.Raw("groupfile"), 256, func(f []string) {
		if len(f) < 35 {
			return
		}
		var g EnemyGroup
		for strings.HasPrefix(f[0], "  ") {
			f[0] = f[0][1:]
		}
		g.Names = [2]string{legacyPrefix(f[0], 31), legacyPrefix(f[1], 31)}
		fill(g.Fields[:], -1)
		columns(f[2:], g.Fields[:])
		seen := map[int32]bool{}
		for i := range g.Enemies {
			id := g.Fields[3+i]
			idx, ok := c.First[id]
			if id == -1 || !ok {
				g.Fields[3+i] = -1
				g.Enemies[i] = -1
				continue
			}
			if seen[id] {
				return
			}
			seen[id] = true
			g.Enemies[i] = idx
		}
		if len(seen) > 0 {
			c.Groups = append(c.Groups, g)
		}
	})
	c.AI = parseAI(d.Raw("enemyaifile"))
	var talk [26]int32
	fill(talk[:], -1)
	rows(d.Raw("enemymsgfile"), 256, func(f []string) {
		columns(f, talk[:])
		if len(f) < 26 {
			return
		}
		if _, ok := c.TalkIndex[talk[0]]; !ok {
			c.TalkIndex[talk[0]] = len(c.Talks)
		}
		c.Talks = append(c.Talks, talk)
		fill(talk[:], -1)
	})
	d.Enemies = c
	return nil
}
