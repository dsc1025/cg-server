package resource

import "gopkg.in/yaml.v3"

type Morph [][3]int32
type Appearance struct {
	Morph, PUK2, Guise Morph
	Covers             map[int32]int32
	Gear               map[int32]int
}

func parseMorph(raw string, initial int32) Morph {
	var out Morph
	var v [3]int32
	fill(v[:], initial)
	rows(raw, func(f []string) {
		columns(f, v[:])
		if len(f) >= 3 {
			out = append(out, v)
			fill(v[:], initial)
		}
	})
	return out
}
func (d *Data) appearance() Appearance {
	a := Appearance{Morph: parseMorph(d.Raw("morphfile"), 0), PUK2: parseMorph(d.Raw("morphpuk2file"), -1), Guise: parseMorph(d.Raw("guisefile"), 0)}
	if !d.Available("headgear") || !d.Available("headcoverlistfile") {
		return a
	}
	root, e := ParseYAML("headgear", d.files["headgear"])
	if e != nil {
		return a
	}
	a.Covers = parseCovers(d.Raw("headcoverlistfile"))
	a.Gear = map[int32]int{}
	if root != nil && root.Kind == yaml.MappingNode {
		for i, k := range []string{"front", "back", "pet0", "pet1", "pet2"} {
			for j := 0; j < len(root.Content); j += 2 {
				if root.Content[j].Value != k {
					continue
				}
				v := root.Content[j+1]
				if v.Kind == yaml.SequenceNode {
					for _, n := range v.Content {
						if id, ok := Integer(n); ok && id > 0 {
							a.Gear[id] = i + 1
						}
					}
				}
				break
			}
		}
	}
	return a
}
func parseCovers(raw string) map[int32]int32 {
	covers := map[int32]int32{}
	rows(raw, func(f []string) { covers[decimal(f[0])] = decimal(f[min(1, len(f)-1)]) })
	return covers
}

func (a Appearance) Allowed(id int32) bool {
	if uint32(id)-101000 <= 999 || uint32(id)-107000 <= 999 {
		return true
	}
	for _, v := range a.PUK2 {
		if v[0] == id {
			return v[2] != 0
		}
	}
	return false
}
func (m Morph) Choose(level int32, r Random) (int32, bool) {
	var ids []int32
	for _, v := range m {
		if v[1] <= level {
			ids = append(ids, v[2])
		}
	}
	if len(ids) == 0 {
		return 0, false
	}
	i := 0
	if len(ids) > 1 {
		if r == nil {
			return 0, false
		}
		i = r(0, len(ids)-1)
	}
	if i < 0 || i >= len(ids) {
		return 0, false
	}
	return ids[i], true
}
func (a Appearance) image(id int32) int32 {
	if a.Covers != nil {
		return a.Covers[id]
	}
	if id >= 607700 && id <= 607754 {
		return 114170 + id - 607700
	}
	if id >= 650100 && id <= 650127 {
		return [...]int32{114206, 114196, 114173, 114174, 114208, 114189, 114190, 114191, 114192, 114193, 114177, 114185, 114186, 114187, 114188, 114207, 114204, 114175, 114197, 114184, 114181, 114182, 114202, 114180, 114203, 114210, 114178, 114195}[id-650100]
	}
	return 0
}
func (a Appearance) Effects(mode int, ids [8]int32, enabled [8]bool) [3]int32 {
	v := [3]int32{-1, -1, -1}
	front, back := 0, 3
	for i, id := range ids {
		if front >= back {
			break
		}
		if !enabled[i] {
			continue
		}
		image := a.image(id)
		if image <= 0 {
			continue
		}
		if mode != 2 {
			v[0] = image
		} else if front == 0 && a.Gear[image] > 0 {
			back--
			v[back] = image
		} else {
			v[front] = image
			front++
		}
	}
	return v
}
