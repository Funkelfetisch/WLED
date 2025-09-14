all:
    ./build-all.sh

buildfs:
    pio run -t buildfs

uploadfs:
    pio run -t uploadfs

.PHONY: rebase-squash
rebase-squash:
    git fetch mm
    git checkout main
    git reset --soft mm/mdev
    git commit -m "Squashed commit of main changes on top of mm/mdev"
    @echo "Squashed rebase complete. You are now on main."

upload-firmware:
ifdef IP
ifndef ENV
ifndef PIOENV
    $(error "No build environment specified. Please pass ENV (e.g., make upload-firmware IP=192.168.1.50 ENV=your_env) or set PIOENV in your VSCode session.")
endif
endif
    @echo "Uploading firmware from environment: $(if $(ENV),$(ENV),$(PIOENV))"
    curl -F "file=@.pio/build/$(if $(ENV),$(ENV),$(PIOENV))/firmware.bin" http://$(IP)/update
else
    @echo "Please supply device IP: make upload-firmware IP=192.168.1.50"
endif