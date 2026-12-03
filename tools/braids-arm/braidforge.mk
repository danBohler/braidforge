include braids/makefile

$(BUILD_ROOT)braids/ui.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/settings.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/snapshot_writer.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/snapshot_reader.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/snapshot_codec.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/snapshot_engine.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/global_storage.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/audio_save_transition.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/storage_migration_sim.o: CCFLAGS += -Os
$(BUILD_ROOT)braids/cursus_engine.o: CCFLAGS += -Os -DCURSUS_MODES=3
