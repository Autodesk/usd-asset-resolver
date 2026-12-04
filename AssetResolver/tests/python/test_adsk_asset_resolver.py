#
# Copyright 2025 Autodesk
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#


import unittest

from pxr import Ar
import AdskUsdAssetResolver

class TestAdskUsdAssetResolverExposure(unittest.TestCase):
    @unittest.skip("This test is temporarily disabled - not functional on build pipeline.")
    def test_instance(self):
        '''Test to verify the underlying resolver is Adsk's '''
        self.assertTrue(isinstance(Ar.GetUnderlyingResolver(), AdskUsdAssetResolver.Resolver))

class TestAdskUsdResolverContextMethods(unittest.TestCase):

    def test_tokenAPI(self):
        '''Test the token mapping API related calls'''
        ctx = AdskUsdAssetResolver.ResolverContext()
        self.assertEqual(len(ctx.GetTokenMappingPairs()), 0)
        ctx.AddTokenMappingPair('legume', 'patate')
        self.assertEqual(len(ctx.GetTokenMappingPairs()), 1)
        ctx.RemoveTokenMappingByKey('patate') # should have no effect
        self.assertEqual(len(ctx.GetTokenMappingPairs()), 1)
        ctx.RemoveTokenMappingByKey('legume')
        self.assertEqual(len(ctx.GetTokenMappingPairs()), 0)
        
        def dyn_token():
            return "dynamic"
        ctx.AddTokenMappingPair('dyn', dyn_token)
        self.assertEqual(len(ctx.GetTokenMappingPairs()), 1)
        tokens = ctx.GetTokenMappingPairs()
        self.assertEqual(tokens[0][0], 'dyn')
        self.assertEqual(tokens[0][1], '</dynamic>')

    @unittest.skip("This test is temporarily disabled - issue with remove.")
    def test_searchPathAPI(self):
        '''Test the search path API related calls'''
        ctx = AdskUsdAssetResolver.ResolverContext()
        self.assertEqual(len(ctx.GetSearchPaths()), 0)
        ctx.AddSearchPath('d:\\temp')
        ctx.AddSearchPath('C:\\temp')
        self.assertEqual(len(ctx.GetSearchPaths()), 2)
        ctx.RemoveSearchPath('c:/tempo') # should have no effect
        self.assertEqual(len(ctx.GetSearchPaths()), 2)
        ctx.RemoveSearchPath('c:\\temp')
        self.assertEqual(len(ctx.GetSearchPaths()), 1)
        ctx.ClearSearchPath()
        self.assertEqual(len(ctx.GetSearchPaths()), 0)

# Create a TestSuite and add tests to it
def suite():
    test_suite = unittest.TestSuite()
    test_suite.addTest(unittest.makeSuite(TestAdskUsdAssetResolverExposure))
    test_suite.addTest(unittest.makeSuite(TestAdskUsdResolverContextMethods))
    return test_suite

# Run the tests using TextTestRunner
if __name__ == '__main__':
    runner = unittest.TextTestRunner(verbosity=2) # verbosity=2 provides more detailed output
    runner.run(suite())