/*******************************************************************************

Copyright (c) 2024, Perforce Software, Inc.  All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1.  Redistributions of source code must retain the above copyright
    notice, this list of conditions and the following disclaimer.

2.  Redistributions in binary form must reproduce the above copyright
    notice, this list of conditions and the following disclaimer in the
    documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL PERFORCE SOFTWARE, INC. BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

*******************************************************************************/

/*******************************************************************************
 * Name     : PythonKeepAlive.cpp
 *
 * Author   : Himanshu Jain <hjain@perforce.com>
 *
 * Description  : C++ subclass for KeepAlive used by Python KeepAlive.
 *                Allows Perforce API to implement a customized IsAlive function
 *
 * $Id: //depot/main/p4-python/PythonKeepAlive.cpp#1 $
 *
 ******************************************************************************/

#include <Python.h>
#include <keepalive.h>
#include "PythonThreadGuard.h"
#include "PythonKeepAlive.h"

PythonKeepAlive::PythonKeepAlive()
    : py_callable(Py_None), isSet(false), excType(NULL), excValue(NULL), excTb(NULL) {
    // Increment the reference count for the callable
    Py_INCREF(py_callable);
}

PythonKeepAlive::~PythonKeepAlive() {
    // Decrement the reference count for the callable
    Py_DECREF(py_callable);
    ClearException();
}

void PythonKeepAlive::SetCallable(PyObject* callable) {
    PyObject* old = py_callable;
    Py_INCREF(callable);
    py_callable = callable;
    isSet.store(callable != Py_None);
    Py_DECREF(old);
}

int PythonKeepAlive::IsAlive() {

    if (!isSet.load())
        return( 1 );

    EnsurePythonLock guard;

    PyObject* callable = py_callable;
    if (callable == Py_None)
        return( 1 );

    PyObject *errType, *errValue, *errTb;
    PyErr_Fetch(&errType, &errValue, &errTb);

    Py_INCREF(callable);
    PyObject* result = PyObject_CallObject(callable, NULL);
    Py_DECREF(callable);

    int alive = 1;
    if (result == NULL) {
        if (excType)
            PyErr_Clear();
        else
            PyErr_Fetch(&excType, &excValue, &excTb);
        alive = 0;
    }
    else {
        if (PyLong_Check(result)) {
            int truth = PyObject_IsTrue(result);
            if (truth < 0) {
                if (excType)
                    PyErr_Clear();
                else
                    PyErr_Fetch(&excType, &excValue, &excTb);
                alive = 0;
            }
            else if (!truth) {
                alive = 0;
            }
        }
        Py_DECREF(result);
    }

    PyErr_Restore(errType, errValue, errTb);
    return( alive );
}

bool PythonKeepAlive::TakeException(PyObject** type, PyObject** value, PyObject** tb) {
    if (!excType)
        return false;

    *type = excType;
    *value = excValue;
    *tb = excTb;
    excType = excValue = excTb = NULL;
    return true;
}

void PythonKeepAlive::ClearException() {
    Py_CLEAR(excType);
    Py_CLEAR(excValue);
    Py_CLEAR(excTb);
}