MODULOS := planificador placa core storage

.PHONY: all utils $(MODULOS) clean

all: utils $(MODULOS)

utils:
	@$(MAKE) --no-print-directory -C utils

$(MODULOS): utils
	@$(MAKE) --no-print-directory -C $@

clean:
	@for m in utils $(MODULOS); do $(MAKE) --no-print-directory -C $$m clean; done
	@rm -f */*.log
