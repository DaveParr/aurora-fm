CXX      = g++
CXXFLAGS = -std=c++14 -Wall -I..

DOCTEST_URL = https://raw.githubusercontent.com/doctest/doctest/master/doctest/doctest.h
DOCTEST_H   = doctest.h

all: $(DOCTEST_H) test_fm
	./test_fm

$(DOCTEST_H):
	curl -sSL $(DOCTEST_URL) -o $@

test_fm: test_fm.cpp ../fm.h $(DOCTEST_H)
	$(CXX) $(CXXFLAGS) -o $@ $<

clean:
	rm -f test_fm $(DOCTEST_H)
