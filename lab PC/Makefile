.PHONY: clean all

all : producer consumer

producer: producer.cpp
	g++ -Wall -Wextra producer.cpp -o producer -pthread -lrt

consumer: consumer.cpp
	g++ -Wall -Wextra consumer.cpp -o consumer -pthread -lrt

clean:
	rm -f producer consumer