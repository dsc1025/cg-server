package resource

import (
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"unicode/utf8"
)

type HouseContract struct {
	Account, Character, Identifier string
	Registration, Expires          int32
}

func contractFile(dir string, floor, x, y int) (string, error) {
	if dir == "" || floor < 0 || x < 0 || y < 0 {
		return "", os.ErrInvalid
	}
	return filepath.Join(dir, fmt.Sprintf("%d_%d_%d", floor, x, y)), nil
}
func RemoveContract(dir string, floor, x, y int) error {
	p, err := contractFile(dir, floor, x, y)
	if err != nil {
		return err
	}
	info, err := os.Lstat(p)
	if os.IsNotExist(err) {
		return nil
	}
	if err != nil {
		return err
	}
	if !info.Mode().IsRegular() {
		return os.ErrInvalid
	}
	err = os.Remove(p)
	if os.IsNotExist(err) {
		return nil
	}
	return err
}

func (c HouseContract) valid() bool {
	for _, v := range []string{c.Account, c.Character, c.Identifier} {
		if v == "" || !utf8.ValidString(v) || strings.ContainsAny(v, "\r\n\x00") {
			return false
		}
	}
	return len(c.Account) < 32 && len(c.Character) < 32 && len(c.Identifier) < 64 && c.Registration >= 0 && c.Expires >= 0
}
func (c HouseContract) Store(dir string, floor, x, y int) error {
	p, err := contractFile(dir, floor, x, y)
	if err != nil || !c.valid() {
		return os.ErrInvalid
	}
	if err := os.MkdirAll(dir, 0700); err != nil {
		return err
	}
	return replaceFile(p, []byte(fmt.Sprintf("%s\n%d\n%s\n%d\n%s\n", c.Account, c.Registration, c.Character, c.Expires, c.Identifier)))
}
func LoadContract(dir string, floor, x, y int) (HouseContract, error) {
	var c HouseContract
	p, err := contractFile(dir, floor, x, y)
	if err != nil {
		return c, err
	}
	b, err := ReadText(p)
	if err != nil {
		return c, err
	}
	fields := strings.Split(strings.TrimSuffix(strings.ReplaceAll(string(b), "\r\n", "\n"), "\n"), "\n")
	if len(fields) != 5 {
		return c, os.ErrInvalid
	}
	c.Account, c.Character, c.Identifier = fields[0], fields[2], fields[4]
	for i, out := range []*int32{&c.Registration, &c.Expires} {
		v := fields[1+2*i]
		n, err := strconv.ParseInt(strings.TrimLeft(v, " \t\v\f"), 10, 32)
		if len(v) >= 32 || err != nil {
			return HouseContract{}, os.ErrInvalid
		}
		*out = int32(n)
	}
	if !c.valid() {
		return HouseContract{}, os.ErrInvalid
	}
	return c, nil
}
