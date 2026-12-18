package resource

import (
	"errors"
	"fmt"
	"gopkg.in/yaml.v3"
)

type Ship struct {
	Name   string
	Fields [34]int32
}
type Harbor struct {
	Name   string
	Fields [7]int32
}
type Boss struct {
	Name   string
	Fields [7]int32
	Front  bool
}
type Travel struct {
	Ships        map[int32]Ship
	Harbors      map[int32]Harbor
	Bosses       map[int32]Boss
	RandomBosses []Boss
	Points       LoginPoints
}

func (s Ship) Route() [][3]int32 {
	var route [][3]int32
	for i := 19; i < 34; i += 3 {
		stop := [3]int32(s.Fields[i : i+3])
		if stop[0] != 0 && stop[1] != 0 && stop[2] != 0 {
			route = append(route, stop)
		}
	}
	return route
}
func (t *Travel) ships(raw string) error {
	t.Ships = make(map[int32]Ship)
	groups := map[int32]bool{}
	var highest int32
	stopped := false
	rows(raw, 256, func(f []string) {
		if stopped {
			return
		}
		s := Ship{Name: clip(f[0], 31)}
		columns(f[1:], s.Fields[:])
		id := s.Fields[0]
		highest = max(highest, id/1000)
		if id < 0 || len(f) > 35 {
			stopped = true
			if id < 0 {
				highest = -1
			}
			return
		}
		groups[id/1000] = true
		t.Ships[id] = s
	})
	if highest < 0 || int(highest)+1 != len(groups) {
		return errors.New("invalid ship group")
	}
	return nil
}
func (t *Travel) harbors(raw string) error {
	t.Harbors = make(map[int32]Harbor)
	var highest int32
	rows(raw, 256, func(f []string) {
		h := Harbor{Name: clip(f[0], 31)}
		columns(f[1:], h.Fields[:])
		id := h.Fields[0]
		if id < 0 || highest < 0 {
			highest = -1
			return
		}
		highest = max(highest, id)
		t.Harbors[id] = h
	})
	if highest < 1 {
		return errors.New("invalid harbor id")
	}
	return nil
}
func (t *Travel) bosses(raw string) {
	var entries []Boss
	rows(raw, 256, func([]string) { entries = append(entries, Boss{}) })
	front, back, count := 0, len(entries), 0
	rows(raw, 256, func(f []string) {
		if len(f) < 8 {
			return
		}
		b := Boss{Front: decimal(f[7]) != 0}
		columns(f, b.Fields[:])
		if len(f) >= 9 {
			b.Name = f[8]
			if len(f) > 9 || len(b.Name) >= 64 {
				b.Name = legacyPrefix(b.Name, 63)
			}
			count++
		}
		if b.Front {
			entries[front] = b
			front++
		} else {
			back--
			entries[back] = b
		}
	})
	t.RandomBosses = entries[:front:front]
	t.Bosses = make(map[int32]Boss)
	for _, b := range entries[:count] {
		if _, ok := t.Bosses[b.Fields[0]]; !ok {
			t.Bosses[b.Fields[0]] = b
		}
	}
}
func (t *Travel) SelectBoss(id int32, r Random) (Boss, bool) {
	if id > 0 {
		b, ok := t.Bosses[id]
		return b, ok
	}
	if id == 0 && len(t.RandomBosses) > 0 && r != nil {
		i := r(0, len(t.RandomBosses)-1)
		if i >= 0 && i < len(t.RandomBosses) {
			return t.RandomBosses[i], true
		}
	}
	return Boss{}, false
}
func (b Boss) Argument(fallback int32) string {
	f := b.Fields
	if f[6] <= 0 {
		f[6] = fallback
	}
	return fmt.Sprintf("%d|%d|%d|%d|%d", f[3], f[4], f[5], f[2], f[6])
}

type LoginPoint [4]int32
type LoginPoints map[int32][]LoginPoint

func loginPoints(data []byte) (LoginPoints, error) {
	root, err := ParseYAML("loginpointfile", data)
	p := make(LoginPoints)
	if err != nil || root == nil || root.Kind != yaml.MappingNode {
		return p, err
	}
	for i := 0; i < len(root.Content); i += 2 {
		k, v := root.Content[i], root.Content[i+1]
		if k.Kind != yaml.ScalarNode {
			return nil, errors.New("invalid login point key")
		}
		id, ok := Integer(k)
		if k.Value == "init" && k.ShortTag() != "!!null" {
			id, ok = -1, true
		}
		if !ok || id < -1 || v.Kind != yaml.SequenceNode {
			continue
		}
		p[id] = nil
		for _, row := range v.Content {
			if row.Kind != yaml.SequenceNode || len(row.Content) != 4 {
				continue
			}
			point := LoginPoint{0, 1000, 141, 148}
			for j, n := range row.Content {
				if x, ok := Integer(n); ok {
					point[j] = x
				}
			}
			p[id] = append(p[id], point)
		}
	}
	return p, nil
}
func (p LoginPoints) Select(saved bool, id int32, first bool, r Random) (LoginPoint, bool) {
	if !saved {
		id = -1
	} else if _, ok := p[id]; !ok {
		id = 0
	}
	list := p[id]
	i := 0
	if len(list) > 1 && (saved || !first) {
		if r == nil {
			return LoginPoint{}, false
		}
		i = r(0, len(list)-1)
	}
	if i < 0 || i >= len(list) {
		return LoginPoint{}, false
	}
	return list[i], true
}
