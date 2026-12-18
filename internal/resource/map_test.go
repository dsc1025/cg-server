package resource

import (
	"encoding/binary"
	"os"
	"path/filepath"
	"slices"
	"testing"
)

func mapSample(ext bool) []byte {
	b := make([]byte, 44)
	copy(b, "LS2MAP")
	copy(b[8:], "地图")
	b[7] = 1
	b[41] = 2
	b[43] = 1
	if ext {
		b[6] = 255
		b[7] = 255
		b = append(b, 0, 0, 0, 15, 0, 1, 0, 1, 0, 0, 1, 2, 0, 8, 9)
	}
	b = append(b, 0, 5, 1, 1, 0, 7, 0, 9)
	if ext {
		b = append(b, 1, 2, 0, 3)
	}
	return b
}
func TestMap(t *testing.T) {
	for _, ext := range []bool{false, true} {
		b := mapSample(ext)
		for i := range b {
			if m, e := ParseMap(0, b[:i]); e == nil || m != nil {
				t.Fatal(ext, i)
			}
		}
		m, e := ParseMap(0, append(b, 7, 8))
		if e != nil || m.Width != 2 || m.Height != 1 || m.Name != "地图" || !slices.Equal(m.Tiles, []uint16{5, 257}) || !slices.Equal(m.Objects, []uint16{7, 9}) || !slices.Equal(m.Tail, []byte{7, 8}) {
			t.Fatal(m, e)
		}
		if ext {
			if !slices.Equal(m.Collision, []uint16{258, 3}) || m.ID != 65537 || m.Battle != 258 || m.BGM != 8 || len(m.Extension) != 11 {
				t.Fatal(m)
			}
			for _, n := range []uint32{0, 13, 0xffffffff} {
				binary.BigEndian.PutUint32(b[44:], n)
				if _, e = ParseMap(0, b); e == nil {
					t.Fatal(n)
				}
			}
		} else if m.ID != 1 || m.Collision != nil {
			t.Fatal(m)
		}
	}
}
func TestRealMapLayers(t *testing.T) {
	paths, _ := filepath.Glob("../../data/map/*")
	var counts [2]int
	for _, p := range paths {
		b, e := os.ReadFile(p)
		if e != nil || len(b) < 44 || string(b[:6]) != "LS2MAP" {
			continue
		}
		idx := 0
		offset := 44
		if b[6] == 255 && b[7] == 255 {
			idx = 1
			offset += int(binary.BigEndian.Uint32(b[44:]))
		}
		if counts[idx] >= 3 {
			continue
		}
		m, e := ParseMap(0, b)
		if e != nil {
			t.Fatal(p, e)
		}
		for _, layer := range [][]uint16{m.Tiles, m.Objects, m.Collision} {
			for _, v := range layer {
				if v != uint16(b[offset])<<8|uint16(b[offset+1]) {
					t.Fatal(p, offset)
				}
				offset += 2
			}
		}
		counts[idx]++
		if counts == [2]int{3, 3} {
			break
		}
	}
	t.Log(counts)
	if counts[0]+counts[1] == 0 {
		t.Fatal("no maps")
	}
}

func TestMapNameEncoding(t *testing.T) {
	for raw, want := range map[string]string{
		"地图":                       "地图",
		"\xdc\xbd\xc0\xd9\xd1\xc5": "芙蕾雅",
		"\xd2\xbd\xd4\xba":         "医院",
		"\xa4\x40":                 "一",
	} {
		if name := mapName(0, []byte(raw)); name != want {
			t.Fatalf("%x: %q, want %q", raw, name, want)
		}
	}
	if name := mapName(1, []byte("ҽԺ")); name != "ҽԺ" {
		t.Fatal(name)
	}
}
