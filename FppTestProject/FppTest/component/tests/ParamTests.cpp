// ======================================================================
// \title  ParamTests.cpp
// \author T. Chieu
// \brief  cpp file for parameter tests
//
// \copyright
// Copyright (C) 2009-2023 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "Tester.hpp"

// ----------------------------------------------------------------------
// Parameter tests
// ----------------------------------------------------------------------

void Tester ::testParam() {
    ASSERT_TRUE(component.isConnected_prmGetOut_OutputPort(0));
    component.loadParameters();

    Fw::ParamValid valid;

    bool boolVal = component.paramGet_ParamBool(valid);
    ASSERT_EQ(valid, prmValid);
    if (valid == Fw::ParamValid::VALID) {
        ASSERT_EQ(boolVal, boolPrm.args.val);
    }

    U32 u32Val = component.paramGet_ParamU32(valid);
    ASSERT_EQ(valid, prmValid);
    if (valid == Fw::ParamValid::VALID) {
        ASSERT_EQ(u32Val, u32Prm.args.val);
    }

    Fw::ParamString stringVal = component.paramGet_ParamString(valid);
    if (valid == Fw::ParamValid::VALID) {
        ASSERT_EQ(stringVal, stringPrm.args.val);
    } else {
        ASSERT_EQ(valid, Fw::ParamValid::DEFAULT);
    }

    FormalParamEnum enumVal = component.paramGet_ParamEnum(valid);
    ASSERT_EQ(valid, prmValid);
    if (valid == Fw::ParamValid::VALID) {
        ASSERT_EQ(enumVal, enumPrm.args.val);
    }

    FormalParamArray arrayVal = component.paramGet_ParamArray(valid);
    if (valid == Fw::ParamValid::VALID) {
        ASSERT_EQ(arrayVal, arrayPrm.args.val);
    } else {
        ASSERT_EQ(valid, Fw::ParamValid::DEFAULT);
    }

    FormalParamStruct structVal = component.paramGet_ParamStruct(valid);
    ASSERT_EQ(valid, prmValid);
    if (valid == Fw::ParamValid::VALID) {
        ASSERT_EQ(structVal, structPrm.args.val);
    }
}

void Tester ::testParamReloadChangeDetection() {
    // Verifies that loadParameters() only notifies parameterUpdated() for
    // parameters whose value actually changed. A global RELOAD_PARAMETERS (which
    // calls loadParameters() on every component) must not re-notify a component
    // whose parameters are unchanged, and a single changed field of a struct
    // parameter must still be caught.
    ASSERT_TRUE(component.isConnected_prmGetOut_OutputPort(0));
    this->setPrmValid(Fw::ParamValid::VALID);

    // Known baseline values for every parameter.
    boolPrm.args.val = true;
    u32Prm.args.val = 7;
    structPrm.args.val = FormalParamStruct();  // deterministic default-constructed

    // (a) First/baseline load: every parameter starts UNINIT, so the first
    //     loadParameters() must notify all of them (UNINIT semantics),
    //     independent of their values.
    component.clearParamUpdates();
    component.loadParameters();
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMBOOL), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMU32), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRING), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMENUM), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMARRAY), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRUCT), 1u);

    // (b) Reload with IDENTICAL values -> no parameter is re-notified.
    component.clearParamUpdates();
    component.loadParameters();
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMBOOL), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMU32), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRING), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMENUM), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMARRAY), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRUCT), 0u);

    // (c) Change exactly one scalar parameter -> only that one is notified.
    component.clearParamUpdates();
    u32Prm.args.val = 99;
    component.loadParameters();
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMU32), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMBOOL), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRING), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMENUM), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMARRAY), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRUCT), 0u);

    // (d) Change exactly one FIELD of the struct parameter (x), leaving y/z/z0
    //     untouched -> the struct parameter is notified (generated operator!=
    //     must detect a single-field difference), and nothing else is.
    component.clearParamUpdates();
    FormalParamStruct changed = structPrm.args.val;
    changed.set(changed.get_x() + 1, changed.get_y(), changed.get_z(), changed.get_z0());
    structPrm.args.val = changed;
    component.loadParameters();
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRUCT), 1u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMU32), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMBOOL), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRING), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMENUM), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMARRAY), 0u);
}

void Tester ::testParamValidityTransitionNotifies() {
    // A reload that changes only a parameter's VALIDITY -- with a byte-identical
    // value -- must still notify (the gate's `validity != previous` branch).
    //
    // Literal VALID->INVALID is not a notify path here: parameterLoaded() asserts
    // VALID||DEFAULT, and under the prmdb-load-safe-defaults load semantics
    // loadParameters() never drives a parameter VALID->INVALID (that only arises
    // from a deserialize failure). The notifiable equal-bytes validity transition
    // is DEFAULT->VALID, exercised here on ParamString (which has a default). A
    // per-parameter INVALID injection keeps the no-default parameters VALID so
    // they never reach the UNINIT state that parameterLoaded() would assert on.
    ASSERT_TRUE(component.isConnected_prmGetOut_OutputPort(0));
    this->setPrmValid(Fw::ParamValid::VALID);

    // Load 1: the DB reports every parameter VALID except ParamString, which it
    // reports absent -> ParamString settles to DEFAULT (holding its default
    // value); every other parameter is VALID.
    this->m_forceInvalidLocalId = component.PARAMID_PARAMSTRING;
    component.loadParameters();
    Fw::ParamValid valid;
    (void)component.paramGet_ParamString(valid);
    ASSERT_EQ(valid, Fw::ParamValid::DEFAULT);

    // Load 2: ParamString now reports VALID with a byte-identical value, so it
    // transitions DEFAULT -> VALID with no value change -- and must still notify.
    stringPrm.args.val = component.paramGet_ParamString(valid);  // == current default
    this->m_forceInvalidLocalId = static_cast<FwPrmIdType>(-1);  // clear the override
    component.clearParamUpdates();
    component.loadParameters();
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMSTRING), 1u);
    // A parameter whose value and validity are both unchanged is not re-notified.
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMU32), 0u);
    ASSERT_EQ(component.paramUpdateCount(component.PARAMID_PARAMBOOL), 0u);
}

void Tester ::testParamCommand(FwIndexType portNum, FppTest::Types::BoolParam& data) {
    Fw::CmdArgBuffer buf;

    // Test unsuccessful saving of param
    this->sendRawCmd(component.OPCODE_PARAMBOOL_SAVE, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, component.OPCODE_PARAMBOOL_SAVE, 1, Fw::CmdResponse::EXECUTION_ERROR);

    this->connectPrmSetIn();
    ASSERT_TRUE(component.isConnected_prmSetOut_OutputPort(portNum));

    // Test incorrect deserialization when setting param
    this->sendRawCmd(component.OPCODE_PARAMBOOL_SET, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, component.OPCODE_PARAMBOOL_SET, 1, Fw::CmdResponse::VALIDATION_ERROR);

    // Test successful setting of param
    this->paramSet_ParamBool(data.args.val, Fw::ParamValid::VALID);
    this->paramSend_ParamBool(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, component.OPCODE_PARAMBOOL_SET, 1, Fw::CmdResponse::OK);

    // Test successful saving of param
    this->paramSave_ParamBool(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(4);
    ASSERT_CMD_RESPONSE(3, component.OPCODE_PARAMBOOL_SAVE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(boolPrm.args.val, data.args.val);
}

void Tester ::testParamCommand(FwIndexType portNum, FppTest::Types::U32Param& data) {
    Fw::CmdArgBuffer buf;

    // Test unsuccessful saving of param
    this->sendRawCmd(component.OPCODE_PARAMU32_SAVE, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, component.OPCODE_PARAMU32_SAVE, 1, Fw::CmdResponse::EXECUTION_ERROR);

    this->connectPrmSetIn();
    ASSERT_TRUE(component.isConnected_prmSetOut_OutputPort(portNum));

    // Test incorrect deserialization when setting param
    this->sendRawCmd(component.OPCODE_PARAMU32_SET, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, component.OPCODE_PARAMU32_SET, 1, Fw::CmdResponse::VALIDATION_ERROR);

    // Test successful setting of param
    this->paramSet_ParamU32(data.args.val, Fw::ParamValid::VALID);
    this->paramSend_ParamU32(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, component.OPCODE_PARAMU32_SET, 1, Fw::CmdResponse::OK);

    // Test successful saving of param
    this->paramSave_ParamU32(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(4);
    ASSERT_CMD_RESPONSE(3, component.OPCODE_PARAMU32_SAVE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(u32Prm.args.val, data.args.val);
}

void Tester ::testParamCommand(FwIndexType portNum, FppTest::Types::PrmStringParam& data) {
    Fw::CmdArgBuffer buf;

    // Test unsuccessful saving of param
    this->sendRawCmd(component.OPCODE_PARAMSTRING_SAVE, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, component.OPCODE_PARAMSTRING_SAVE, 1, Fw::CmdResponse::EXECUTION_ERROR);

    this->connectPrmSetIn();
    ASSERT_TRUE(component.isConnected_prmSetOut_OutputPort(portNum));

    // Test incorrect deserialization when setting param
    this->sendRawCmd(component.OPCODE_PARAMSTRING_SET, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, component.OPCODE_PARAMSTRING_SET, 1, Fw::CmdResponse::VALIDATION_ERROR);

    // Test successful setting of param
    this->paramSet_ParamString(data.args.val, Fw::ParamValid::VALID);
    this->paramSend_ParamString(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, component.OPCODE_PARAMSTRING_SET, 1, Fw::CmdResponse::OK);

    // Test successful saving of param
    this->paramSave_ParamString(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(4);
    ASSERT_CMD_RESPONSE(3, component.OPCODE_PARAMSTRING_SAVE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(stringPrm.args.val, data.args.val);
}

void Tester ::testParamCommand(FwIndexType portNum, FppTest::Types::EnumParam& data) {
    Fw::CmdArgBuffer buf;

    // Test unsuccessful saving of param
    this->sendRawCmd(component.OPCODE_PARAMENUM_SAVE, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, component.OPCODE_PARAMENUM_SAVE, 1, Fw::CmdResponse::EXECUTION_ERROR);

    this->connectPrmSetIn();
    ASSERT_TRUE(component.isConnected_prmSetOut_OutputPort(portNum));

    // Test incorrect deserialization when setting param
    this->sendRawCmd(component.OPCODE_PARAMENUM_SET, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, component.OPCODE_PARAMENUM_SET, 1, Fw::CmdResponse::VALIDATION_ERROR);

    // Test successful setting of param
    this->paramSet_ParamEnum(data.args.val, Fw::ParamValid::VALID);
    this->paramSend_ParamEnum(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, component.OPCODE_PARAMENUM_SET, 1, Fw::CmdResponse::OK);

    // Test successful saving of param
    this->paramSave_ParamEnum(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(4);
    ASSERT_CMD_RESPONSE(3, component.OPCODE_PARAMENUM_SAVE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(enumPrm.args.val, data.args.val);
}

void Tester ::testParamCommand(FwIndexType portNum, FppTest::Types::ArrayParam& data) {
    Fw::CmdArgBuffer buf;

    // Test unsuccessful saving of param
    this->sendRawCmd(component.OPCODE_PARAMARRAY_SAVE, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, component.OPCODE_PARAMARRAY_SAVE, 1, Fw::CmdResponse::EXECUTION_ERROR);

    this->connectPrmSetIn();
    ASSERT_TRUE(component.isConnected_prmSetOut_OutputPort(portNum));

    // Test incorrect deserialization when setting param
    this->sendRawCmd(component.OPCODE_PARAMARRAY_SET, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, component.OPCODE_PARAMARRAY_SET, 1, Fw::CmdResponse::VALIDATION_ERROR);

    // Test successful setting of param
    this->paramSet_ParamArray(data.args.val, Fw::ParamValid::VALID);
    this->paramSend_ParamArray(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, component.OPCODE_PARAMARRAY_SET, 1, Fw::CmdResponse::OK);

    // Test successful saving of param
    this->paramSave_ParamArray(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(4);
    ASSERT_CMD_RESPONSE(3, component.OPCODE_PARAMARRAY_SAVE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(arrayPrm.args.val, data.args.val);
}

void Tester ::testParamCommand(FwIndexType portNum, FppTest::Types::StructParam& data) {
    Fw::CmdArgBuffer buf;

    // Test unsuccessful saving of param
    this->sendRawCmd(component.OPCODE_PARAMSTRUCT_SAVE, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, component.OPCODE_PARAMSTRUCT_SAVE, 1, Fw::CmdResponse::EXECUTION_ERROR);

    this->connectPrmSetIn();
    ASSERT_TRUE(component.isConnected_prmSetOut_OutputPort(portNum));

    // Test incorrect deserialization when setting param
    this->sendRawCmd(component.OPCODE_PARAMSTRUCT_SET, 1, buf);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, component.OPCODE_PARAMSTRUCT_SET, 1, Fw::CmdResponse::VALIDATION_ERROR);

    // Test successful setting of param
    this->paramSet_ParamStruct(data.args.val, Fw::ParamValid::VALID);
    this->paramSend_ParamStruct(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, component.OPCODE_PARAMSTRUCT_SET, 1, Fw::CmdResponse::OK);

    // Test successful saving of param
    this->paramSave_ParamStruct(0, 1);

    ASSERT_CMD_RESPONSE_SIZE(4);
    ASSERT_CMD_RESPONSE(3, component.OPCODE_PARAMSTRUCT_SAVE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(structPrm.args.val, data.args.val);
}
