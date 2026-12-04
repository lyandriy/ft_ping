SRC = main.c \
	  utils.c \
	  ping.c \
	  icmp_error.c

OBJ = $(SRC:.c=.o)

NAME = ft_ping

CC = gcc
CFLAGS = -Wall -Werror -Wextra
LDLIBS = -lm

all: $(NAME)

$(NAME): $(OBJ)
	$(CC) $(CFLAGS) $(OBJ) -o $(NAME) $(LDLIBS)

%.o: %.c ping.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
