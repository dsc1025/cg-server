package config

import (
	"bytes"
	"os"
	"path/filepath"
	"strings"
)

type Setup struct {
	Path    string
	Text    map[string]string
	Numbers map[string]int32
}

func LoadSetup(path, host string, debug uint8) (Setup, error) {
	path = filepath.FromSlash(strings.ReplaceAll(path, "\\", "/"))
	var b []byte
	var err error
	if host != "" {
		short, _, _ := strings.Cut(host, ".")
		candidate := path + "." + short
		b, err = os.ReadFile(candidate)
		if err == nil {
			path = candidate
		}
	}
	if host == "" || err != nil {
		b, err = os.ReadFile(path)
		if err != nil {
			return Setup{}, err
		}
	}
	s := Setup{path, make(map[string]string), make(map[string]int32)}
	for len(b) > 0 {
		n := min(255, len(b))
		if i := bytes.IndexByte(b[:n], '\n'); i >= 0 {
			n = i + 1
		}
		line := string(b[:n])
		b = b[n:]
		if i := strings.IndexAny(line, "\r\n\x00"); i >= 0 {
			line = line[:i]
		}
		line = strings.ReplaceAll(strings.ReplaceAll(line, " ", ""), "\t", "")
		k, v, ok := strings.Cut(line, "=")
		if !ok {
			continue
		}
		v, _, _ = strings.Cut(v, "=")
		k = strings.ToLower(k)
		capacity, width, _ := setupField(k)
		if capacity > 0 {
			s.Text[k] = limited(v, capacity)
			continue
		}
		if width == 0 {
			continue
		}
		value := number(v, 10)
		if v == "ON" || v == "OFF" {
			value = 1
		}
		switch width {
		case 1:
			value = int32(uint8(value))
		case 2:
			value = int32(uint16(value))
		}
		s.Numbers[k] = value
	}
	for k, v := range s.Text {
		capacity, _, joined := setupField(k)
		if joined {
			p := s.Text["topdir"] + "/" + v
			s.Text[k] = limited(p[:min(len(p), 255)], capacity)
		}
	}
	s.Numbers["debuglevel"] = max(int32(debug), s.Numbers["debuglevel"])
	return s, nil
}
func (s Setup) Resource(key string) string {
	return filepath.FromSlash(strings.ReplaceAll(s.Text[strings.ToLower(key)], "\\", "/"))
}
