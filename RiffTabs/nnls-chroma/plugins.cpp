/* -*- c-basic-offset: 4 indent-tabs-mode: nil -*-  vi:set ts=8 sts=4 sw=4: */

#define VAMP_BUILD_PLUGIN
#include <vamp/vamp.h>
#include <vamp-sdk/PluginAdapter.h>

#include "NNLSChroma.h"
#include "Chordino.h"
#include "Tuning.h"

static Vamp::PluginAdapter<NNLSChroma> chromaAdapter;
static Vamp::PluginAdapter<Chordino> chordinoAdapter;
static Vamp::PluginAdapter<Tuning> tuningAdapter;

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_MSC_VER)
#define VAMP_PLUG_EXPORT __declspec(dllexport)
#else
#define VAMP_PLUG_EXPORT __attribute__((visibility("default")))
#endif

VAMP_PLUG_EXPORT const VampPluginDescriptor *
vampGetPluginDescriptor(unsigned int version, unsigned int index)
{
    if (version < 1) return 0;

    switch (index) {
    case 0: return chromaAdapter.getDescriptor();
    case 1: return chordinoAdapter.getDescriptor();
    case 2: return tuningAdapter.getDescriptor();
    default: return 0;
    }
}

#ifdef __cplusplus
}
#endif
