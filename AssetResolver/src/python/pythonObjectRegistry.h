//
// Copyright 2025 Autodesk
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
#ifndef PYTHON_OBJECT_HELPERS_H
#define PYTHON_OBJECT_HELPERS_H

#include <pxr/external/boost/python/class.hpp>
#include <pxr/pxr.h>

#include <map>
#include <string>
#include <vector>

//---------------------------------------------------------------------------------------------
/// \brief Keeps track of registered Python classes and allows updating and unregistering them
//---------------------------------------------------------------------------------------------
class PythonObjectRegistry
{
public:
    // To be called when the Python interpreter exits.
    static void OnInterpreterExit();

    // Returns true if the provided object is a Python class.
    static bool IsPythonClass(BOOST_NS::python::object cl);

    // Returns the class name of the provided Python class.
    static std::string ClassName(BOOST_NS::python::object cl);

    // Registers or updates a Python class for the provided key.
    static size_t RegisterPythonObject(BOOST_NS::python::object cl, const std::string& key);

    // Unregister a Python class for a given key.
    static void UnregisterPythonObject(const std::string& key);

protected:
    static const size_t UPDATED = 0xFFFFFFFF;

    // Returns the Python class registered at the provided index.
    static BOOST_NS::python::object GetPythonObject(size_t index) { return _sClassVec[index]; }

private:
    // Static table of all registered Python classes, with associated index:
    typedef std::vector<BOOST_NS::python::object> TClassVec;
    static TClassVec                              _sClassVec;
    typedef std::map<std::string, size_t>         TClassIndex;
    static TClassIndex                            _sIndex;

    static void HookInterpreterExit();
};

#endif // PYTHON_OBJECT_REGISTRY_H
