package config

import (
	"bytes"
	"errors"
	"os"
	"strconv"
	"strings"
	"unicode/utf8"
)

const spaces = " \t\r\n\v\f"

type Primary map[string]string

func LoadPrimary(path string) (Primary, error) {
	b, err := os.ReadFile(path)
	if errors.Is(err, os.ErrNotExist) {
		return nil, nil
	}
	if err != nil {
		return nil, err
	}
	if !utf8.Valid(b) {
		return nil, errors.New("invalid UTF-8 in " + path)
	}
	return parsePrimary(bytes.TrimPrefix(b, []byte("\xef\xbb\xbf"))), nil
}
func parsePrimary(b []byte) Primary {
	p := make(Primary)
	for len(b) > 0 {
		end := bytes.IndexAny(b, "\r\n\x00")
		if end < 0 {
			end = len(b)
		}
		raw := b[:end]
		b = b[min(end+1, len(b)):]
		first, comment, tail := len(raw), len(raw), 0
		var quote byte
		for i, c := range raw {
			switch c {
			case '\'', '"':
				if quote == 0 {
					quote = c
				} else if quote == c {
					quote = 0
				}
			case '#', ';':
				if quote == 0 && comment == len(raw) {
					comment = i - tail
				}
			case ' ', '\t', '\v', '\f':
				tail++
			default:
				tail = 0
				if comment == len(raw) && first == len(raw) {
					first = i
				}
			}
		}
		last := comment - tail
		if last <= first || last-first >= 1024 {
			continue
		}
		line := string(raw[first:last])
		if line[0] == '[' && line[len(line)-1] == ']' {
			break
		}
		key, v, ok := strings.Cut(line, "=")
		key = strings.ToLower(strings.Trim(key, spaces))
		if _, exists := p[key]; ok && !exists {
			p[key] = strings.Trim(v, spaces)
		}
	}
	return p
}

func (p Primary) Text(key, fallback string, capacity int) string {
	if p == nil || capacity <= 1 {
		return ""
	}
	v := p[strings.ToLower(key)]
	if v == "" {
		return limited(fallback, capacity)
	}
	v = limited(v, capacity)
	if len(v) >= 2 && (v[0] == '\'' || v[0] == '"') && v[0] == v[len(v)-1] {
		return v[1 : len(v)-1]
	}
	return v
}
func (p Primary) Integer(key string, fallback int32) int32 {
	v := p[strings.ToLower(key)]
	if v == "" {
		return fallback
	}
	return number(v[:min(len(v), 63)], 0)
}
func number(s string, base int) int32 {
	s = strings.TrimLeft(s, spaces)
	negative := strings.HasPrefix(s, "-")
	if negative || strings.HasPrefix(s, "+") {
		s = s[1:]
	}
	if base == 0 {
		base = 10
		if strings.HasPrefix(s, "0") {
			base = 8
			if strings.HasPrefix(s, "0x") || strings.HasPrefix(s, "0X") {
				base = 16
				s = s[2:]
			}
		}
	}
	n := 0
	for n < len(s) && strings.ContainsRune("0123456789abcdef"[:base], rune(s[n]|32)) {
		n++
	}
	if negative {
		s = "-" + s
		n++
	}
	v, _ := strconv.ParseInt(s[:n], base, 32)
	return int32(v)
}
func (p Primary) PartyExperienceRates() ([5]int32, bool) {
	if p == nil {
		p = Primary{}
	}
	raw := p.Text("partyexprate", "100,125,141,188,235", 4096)
	commas := strings.Count(raw, ",")
	var rates [5]int32
	for i := range rates {
		if i > commas {
			rates[i] = rates[i-1]
			continue
		}
		raw = strings.TrimLeft(raw, ",")
		if raw == "" {
			return rates, false
		}
		var value string
		value, raw, _ = strings.Cut(raw, ",")
		rates[i] = number(value, 10)
	}
	return rates, true
}

func (p Primary) Paths() map[string]string {
	paths := map[string]string{"explistfile": "data/explist.txt",
		"loginpointfile":      "data/loginPoints.yml",
		"passivefile":         "data/passive.yml",
		"itemmaterialextfile": "data/itemmaterial.yml",
		"skillgroupfile":      "data/skillgroup.yml",
		"petstylefile":        "data/petStyle.yml",
		"enemyexplistfile":    "data/enemyexplist.txt",
		"partyexplistfile":    "data/partyexplist.txt",
		"headcoverlistfile":   "data/headcover.txt",
		"itemlimitfile":       "data/itemlimit.txt",
		"suitfile":            "data/suitset.txt"}
	for k, v := range paths {
		paths[k] = p.Text(k, v, 64)
	}
	return paths
}
