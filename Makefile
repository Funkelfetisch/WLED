all:
	./build-all.sh

# Device-specific targets
HELIO_IP = 10.0.0.87
HELIO_ENV = WLED_helio_esp32s3

# Build and upload to HELIO device
helio: helio-build helio-upload

helio-build:
	@echo "Building HELIO firmware..."
	platformio run -e $(HELIO_ENV)

helio-upload:
	@echo "Uploading to HELIO at $(HELIO_IP)..."
	@bash -c 'if [ -f "build_output/release/WLEDMM_14.5.1-dev_HELIO_1.5.bin" ]; then \
		curl -F "update=@build_output/release/WLEDMM_14.5.1-dev_HELIO_1.5.bin" http://$(HELIO_IP)/update; \
	else \
		echo "Error: Firmware file not found. Run make helio-build first."; \
		exit 1; \
	fi'

# Monitor memory on HELIO device
helio-monitor:
	@./monitor_simple.sh $(HELIO_IP)

# Quick status check
helio-status:
	@curl -s http://$(HELIO_IP)/json/info | grep -E '"ver"|"rel"|"freeheap"|"minfreeheap"' | head -5

.PHONY: all helio helio-build helio-upload helio-monitor helio-status