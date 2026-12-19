package resource

import (
	"bytes"
	"encoding/binary"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"unicode/utf8"
)

func replaceFile(path string, b []byte) error {
	f, err := os.CreateTemp(filepath.Dir(path), ".cg-write-*")
	if err != nil {
		return err
	}
	defer func() {
		if f != nil {
			os.Remove(f.Name())
		}
	}()
	_, err = f.Write(b)
	if err == nil {
		err = f.Sync()
	}
	if closeErr := f.Close(); err == nil {
		err = closeErr
	}
	if err == nil {
		err = os.Rename(f.Name(), path)
	}
	if err == nil {
		f = nil
	}
	return err
}
func (d *Data) SaveDungeonMap(dir string, id uint32) error {
	m := d.FindMap(Location{1, id})
	if dir == "" || id == 0 || m == nil || m.ID != id || m.Width < 1 || m.Height < 1 || m.Width > 65535 || m.Height > 65535 || len(m.Tiles) != m.Width*m.Height || len(m.Objects) != len(m.Tiles) {
		return ErrMap
	}
	var b bytes.Buffer
	b.WriteString("LS2MAP")
	word := func(v uint16) { b.WriteByte(byte(v >> 8)); b.WriteByte(byte(v)) }
	word(uint16(m.ID))
	var name [32]byte
	text, _, _ := strings.Cut(m.Name, "\x00")
	for i := 0; i < len(text) && i < 31; {
		r, n := utf8.DecodeRuneInString(text[i:])
		if r == utf8.RuneError && n == 1 || i+n > 31 {
			break
		}
		copy(name[i:], text[i:i+n])
		i += n
	}
	b.Write(name[:])
	word(uint16(m.Width))
	word(uint16(m.Height))
	for _, layer := range [][]uint16{m.Tiles, m.Objects} {
		if err := binary.Write(&b, binary.BigEndian, layer); err != nil {
			return err
		}
	}
	word(uint16(m.DungeonID))
	word(uint16(m.Sequence))
	return replaceFile(filepath.Join(dir, fmt.Sprintf("1_%d", id)), b.Bytes())
}
func (d *Data) dynamicAreas() []Area {
	var out []Area
	for _, a := range d.Areas {
		if a.Fields[4] == 1 {
			out = append(out, a)
		}
	}
	return out
}
func (d *Data) SaveRuntime(s Sources) error { return d.saveRuntime(s, true) }
func (d *Data) saveRuntime(s Sources, all bool) error {
	var files [3]bytes.Buffer
	fields := func(b *bytes.Buffer, v []int32) {
		for _, n := range v {
			fmt.Fprintf(b, "%d\t", n)
		}
	}
	for _, k := range d.Dungeons.order {
		rows := d.Dungeons.active[k]
		for _, line := range rows.NPC {
			n, ok := parseNPC(line)
			if !ok || strings.ContainsAny(line, "\r\n\x00") {
				return errors.New("invalid dungeon NPC")
			}
			fmt.Fprintf(&files[0], "%s\t%s\t", n.TypeName(), n.Name)
			fields(&files[0], n.Fields[:])
			fmt.Fprintln(&files[0], n.Argument)
		}
		for _, line := range rows.Encounters {
			e, ok := parseEncounter(line)
			if !ok {
				return errors.New("invalid dungeon encounter")
			}
			for _, i := range []int{4, 5} {
				if e[i] > e[i+2] {
					e[i], e[i+2] = e[i+2], e[i]
				}
			}
			fields(&files[1], e[:])
			files[1].WriteByte('\n')
		}
	}
	for _, a := range d.Areas {
		if a.Fields[4] != 1 {
			continue
		}
		if strings.ContainsAny(a.Name, "\r\n\t\x00") {
			return errors.New("invalid dungeon area")
		}
		fmt.Fprintf(&files[2], "%s\t", a.Name)
		fields(&files[2], a.Fields[:])
		files[2].WriteByte('\n')
	}
	keys := []string{"dungeonnpcfile", "dungeonencountfile", "tech_areafile"}
	var paths [3]string
	seen := map[string]bool{}
	for _, g := range startup {
		for _, key := range strings.Fields(g.keys) {
			if key == "dungeonnpcfile" || key == "tech_areafile" {
				continue
			}
			if p := s.Path(key); p != "" {
				abs, err := filepath.Abs(p)
				if err != nil {
					return err
				}
				seen[strings.ToLower(abs)] = true
			}
		}
	}
	for i, key := range keys {
		path := s.Path(key)
		if path == "" {
			continue
		}
		abs, err := filepath.Abs(path)
		if err != nil {
			return err
		}
		folded := strings.ToLower(abs)
		if seen[folded] {
			return fmt.Errorf("conflicting runtime path: %s", key)
		}
		seen[folded] = true
		paths[i] = abs
	}
	var failures []error
	for i, path := range paths {
		if path != "" && (all || i == 2) {
			if err := replaceFile(path, files[i].Bytes()); err != nil {
				failures = append(failures, err)
			}
		}
	}
	if len(failures) > 0 {
		return errors.Join(failures...)
	}
	d.savedAreas = d.dynamicAreas()
	d.Dungeons.dirty = false
	return nil
}
func (d *Data) FlushRuntime(s Sources) error {
	if !d.Dungeons.dirty && slices.Equal(d.savedAreas, d.dynamicAreas()) {
		return nil
	}
	return d.saveRuntime(s, d.Dungeons.dirty)
}
