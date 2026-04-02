APPS = default chat mars_base

all:
	@for app in $(APPS); do \
		echo "Building $$app..."; \
		$(MAKE) -C $$app all || exit 1; \
	done

clean:
	@for app in $(APPS); do \
		echo "Cleaning $$app..."; \
		$(MAKE) -C $$app clean; \
	done

default:
	$(MAKE) -C default all

chat:
	$(MAKE) -C chat all

mars_base:
	$(MAKE) -C mars_base all

.PHONY: all clean default chat mars_base